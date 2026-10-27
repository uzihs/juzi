//! Parser for the play_midi note notation (see `NOTATION.md`).
//!
//! Text is parsed into a small syntax tree and then evaluated into a flat list
//! of timed notes. Evaluation carries the "sticky" state (octave, length,
//! velocity, tempo) through the sequence, including through repeats.

use std::fmt;

/// A note with absolute timing, ready to be scheduled.
#[derive(Debug, Clone, PartialEq)]
pub struct Note {
    pub start_secs: f64,
    pub length_secs: f64,
    pub pitch: u8,
    pub velocity: u8,
}

/// The result of parsing a sequence.
#[derive(Debug, Clone, PartialEq)]
pub struct Sequence {
    /// Notes ordered by start time.
    pub notes: Vec<Note>,
    /// Total length including trailing rests, so loops keep their timing.
    pub length_secs: f64,
}

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ParseError {
    pub line: usize,
    pub column: usize,
    pub message: String,
}

impl fmt::Display for ParseError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{}:{}: {}", self.line, self.column, self.message)
    }
}

impl std::error::Error for ParseError {}

pub const DEFAULT_TEMPO: f64 = 120.0;
pub const DEFAULT_VELOCITY: u8 = 100;
pub const DEFAULT_OCTAVE: i32 = 4;
/// A quarter note, as a fraction of a whole note.
const DEFAULT_LENGTH: f64 = 0.25;
const MAX_REPEAT: u32 = 10_000;

pub fn parse(text: &str) -> Result<Sequence, ParseError> {
    let items = Parser::new(text).parse_items(None)?;
    let mut state = State::default();
    let mut notes = Vec::new();
    state.eval(&items, &mut notes)?;
    notes.sort_by(|a, b| a.start_secs.total_cmp(&b.start_secs));
    Ok(Sequence {
        notes,
        length_secs: state.time_secs,
    })
}

// ---------------------------------------------------------------------------
// Syntax tree

#[derive(Debug, Clone)]
struct Pitch {
    /// Semitone within the octave (C = 0), after accidentals; may leave 0..12.
    semitone: i32,
    octave: Option<i32>,
    line: usize,
    column: usize,
}

#[derive(Debug, Clone)]
enum Item {
    Note {
        pitches: Vec<(Pitch, Option<u8>)>,
        length: Option<f64>,
        velocity: Option<u8>,
    },
    Rest {
        length: Option<f64>,
    },
    Tempo(f64),
    Velocity(u8),
    Octave(i32),
    Repeat {
        items: Vec<Item>,
        count: u32,
    },
}

// ---------------------------------------------------------------------------
// Evaluation

struct State {
    time_secs: f64,
    tempo: f64,
    velocity: u8,
    octave: i32,
    length: f64,
}

impl Default for State {
    fn default() -> Self {
        Self {
            time_secs: 0.0,
            tempo: DEFAULT_TEMPO,
            velocity: DEFAULT_VELOCITY,
            octave: DEFAULT_OCTAVE,
            length: DEFAULT_LENGTH,
        }
    }
}

impl State {
    /// Seconds for a length given as a fraction of a whole note (4 beats).
    fn seconds(&self, whole_notes: f64) -> f64 {
        whole_notes * 4.0 * 60.0 / self.tempo
    }

    fn eval(&mut self, items: &[Item], out: &mut Vec<Note>) -> Result<(), ParseError> {
        for item in items {
            match item {
                Item::Note {
                    pitches,
                    length,
                    velocity,
                } => {
                    if let Some(length) = length {
                        self.length = *length;
                    }
                    let length_secs = self.seconds(self.length);
                    for (pitch, note_velocity) in pitches {
                        if let Some(octave) = pitch.octave {
                            self.octave = octave;
                        }
                        out.push(Note {
                            start_secs: self.time_secs,
                            length_secs,
                            pitch: midi_pitch(pitch, self.octave)?,
                            velocity: note_velocity.or(*velocity).unwrap_or(self.velocity),
                        });
                    }
                    self.time_secs += length_secs;
                }
                Item::Rest { length } => {
                    if let Some(length) = length {
                        self.length = *length;
                    }
                    self.time_secs += self.seconds(self.length);
                }
                Item::Tempo(bpm) => self.tempo = *bpm,
                Item::Velocity(velocity) => self.velocity = *velocity,
                Item::Octave(octave) => self.octave = *octave,
                Item::Repeat { items, count } => {
                    for _ in 0..*count {
                        self.eval(items, out)?;
                    }
                }
            }
        }
        Ok(())
    }
}

/// MIDI note number with middle C (C4) = 60.
fn midi_pitch(pitch: &Pitch, octave: i32) -> Result<u8, ParseError> {
    let value = (octave + 1) * 12 + pitch.semitone;
    match u8::try_from(value) {
        Ok(note @ 0..=127) => Ok(note),
        _ => Err(ParseError {
            line: pitch.line,
            column: pitch.column,
            message: format!("note is outside the MIDI range C-1..G9 (got {value})"),
        }),
    }
}

// ---------------------------------------------------------------------------
// Parsing

struct Parser<'a> {
    chars: std::iter::Peekable<std::str::Chars<'a>>,
    line: usize,
    column: usize,
}

impl<'a> Parser<'a> {
    fn new(text: &'a str) -> Self {
        Self {
            chars: text.chars().peekable(),
            line: 1,
            column: 1,
        }
    }

    fn peek(&mut self) -> Option<char> {
        self.chars.peek().copied()
    }

    fn bump(&mut self) -> Option<char> {
        let c = self.chars.next()?;
        if c == '\n' {
            self.line += 1;
            self.column = 1;
        } else {
            self.column += 1;
        }
        Some(c)
    }

    fn error<T>(&self, message: impl Into<String>) -> Result<T, ParseError> {
        Err(ParseError {
            line: self.line,
            column: self.column,
            message: message.into(),
        })
    }

    /// Skips whitespace, bar lines and `;` comments.
    fn skip_blank(&mut self) {
        while let Some(c) = self.peek() {
            if c.is_whitespace() || c == '|' {
                self.bump();
            } else if c == ';' {
                while self.peek().is_some_and(|c| c != '\n') {
                    self.bump();
                }
            } else {
                break;
            }
        }
    }

    /// Parses items until end of input, or until `close` (which is consumed).
    fn parse_items(&mut self, close: Option<char>) -> Result<Vec<Item>, ParseError> {
        let mut items = Vec::new();
        loop {
            self.skip_blank();
            match (self.peek(), close) {
                (None, None) => return Ok(items),
                (None, Some(c)) => return self.error(format!("missing closing '{c}'")),
                (Some(c), Some(expected)) if c == expected => {
                    self.bump();
                    return Ok(items);
                }
                _ => items.push(self.parse_item()?),
            }
        }
    }

    fn parse_item(&mut self) -> Result<Item, ParseError> {
        let Some(c) = self.peek() else {
            return self.error("unexpected end of input");
        };
        match c {
            '[' => self.parse_chord(),
            '(' => self.parse_repeat(),
            'r' | 'R' => {
                self.bump();
                Ok(Item::Rest {
                    length: self.parse_length()?,
                })
            }
            'a'..='g' | 'A'..='G' => self.parse_note(),
            't' | 'v' | 'o' => self.parse_setting(),
            _ => self.error(format!("unexpected '{c}'")),
        }
    }

    fn parse_note(&mut self) -> Result<Item, ParseError> {
        let pitch = self.parse_pitch()?;
        let length = self.parse_length()?;
        let velocity = self.parse_velocity()?;
        Ok(Item::Note {
            pitches: vec![(pitch, None)],
            length,
            velocity,
        })
    }

    fn parse_chord(&mut self) -> Result<Item, ParseError> {
        self.bump(); // '['
        let mut pitches = Vec::new();
        loop {
            self.skip_blank();
            match self.peek() {
                Some(']') => {
                    self.bump();
                    break;
                }
                Some('a'..='g' | 'A'..='G') => {
                    let pitch = self.parse_pitch()?;
                    if self.peek() == Some('/') {
                        return self.error("put the length after ']', not on a chord note");
                    }
                    let velocity = self.parse_velocity()?;
                    pitches.push((pitch, velocity));
                }
                Some(c) => {
                    return self.error(format!("expected a note or ']' in chord, found '{c}'"))
                }
                None => return self.error("missing closing ']'"),
            }
        }
        if pitches.is_empty() {
            return self.error("empty chord");
        }
        let length = self.parse_length()?;
        let velocity = self.parse_velocity()?;
        Ok(Item::Note {
            pitches,
            length,
            velocity,
        })
    }

    fn parse_repeat(&mut self) -> Result<Item, ParseError> {
        self.bump(); // '('
        let items = self.parse_items(Some(')'))?;
        let count = if self.peek() == Some('x') {
            self.bump();
            let count = self.parse_uint("repeat count")?;
            if count == 0 || count > MAX_REPEAT {
                return self.error(format!("repeat count must be 1..={MAX_REPEAT}"));
            }
            count
        } else {
            2
        };
        Ok(Item::Repeat { items, count })
    }

    fn parse_setting(&mut self) -> Result<Item, ParseError> {
        let mut name = String::new();
        while let Some(c) = self.peek().filter(char::is_ascii_alphabetic) {
            name.push(c);
            self.bump();
        }
        if self.peek() != Some('=') {
            return self.error(format!(
                "unknown word '{name}' (settings are tempo=, vel=, oct=)"
            ));
        }
        self.bump();
        match name.as_str() {
            "tempo" => {
                let bpm = self.parse_number("tempo")?;
                if !(1.0..=1000.0).contains(&bpm) {
                    return self.error("tempo must be between 1 and 1000 BPM");
                }
                Ok(Item::Tempo(bpm))
            }
            "vel" => Ok(Item::Velocity(self.parse_velocity_value()?)),
            "oct" => {
                let octave = self.parse_octave()?;
                Ok(Item::Octave(octave))
            }
            _ => self.error(format!("unknown setting '{name}' (use tempo=, vel=, oct=)")),
        }
    }

    fn parse_pitch(&mut self) -> Result<Pitch, ParseError> {
        let (line, column) = (self.line, self.column);
        let letter = self.bump().unwrap_or('C').to_ascii_uppercase();
        let mut semitone = match letter {
            'C' => 0,
            'D' => 2,
            'E' => 4,
            'F' => 5,
            'G' => 7,
            'A' => 9,
            _ => 11,
        };
        loop {
            match self.peek() {
                Some('#') => semitone += 1,
                Some('b') => semitone -= 1,
                _ => break,
            }
            self.bump();
        }
        let octave = match self.peek() {
            Some('-' | '0'..='9') => Some(self.parse_octave()?),
            _ => None,
        };
        Ok(Pitch {
            semitone,
            octave,
            line,
            column,
        })
    }

    fn parse_octave(&mut self) -> Result<i32, ParseError> {
        let negative = self.peek() == Some('-');
        if negative {
            self.bump();
        }
        let value = i32::try_from(self.parse_uint("octave")?).unwrap_or(i32::MAX);
        let octave = if negative { -value } else { value };
        if !(-1..=9).contains(&octave) {
            return self.error("octave must be between -1 and 9");
        }
        Ok(octave)
    }

    /// `/N` with optional dots, tied with `~/M...`. Returns whole-note fractions.
    fn parse_length(&mut self) -> Result<Option<f64>, ParseError> {
        if self.peek() != Some('/') {
            return Ok(None);
        }
        let mut total = 0.0;
        loop {
            if self.peek() != Some('/') {
                return self.error("expected '/' and a length after '~'");
            }
            self.bump();
            let denominator = self.parse_uint("length")?;
            if denominator == 0 || denominator > 256 {
                return self.error("length must be /1 to /256");
            }
            let mut part = 1.0 / f64::from(denominator);
            let mut extra = part;
            while self.peek() == Some('.') {
                self.bump();
                extra /= 2.0;
                part += extra;
            }
            total += part;
            if self.peek() == Some('~') {
                self.bump();
            } else {
                return Ok(Some(total));
            }
        }
    }

    fn parse_velocity(&mut self) -> Result<Option<u8>, ParseError> {
        if self.peek() != Some('@') {
            return Ok(None);
        }
        self.bump();
        self.parse_velocity_value().map(Some)
    }

    fn parse_velocity_value(&mut self) -> Result<u8, ParseError> {
        let value = self.parse_uint("velocity")?;
        match u8::try_from(value) {
            Ok(v @ 1..=127) => Ok(v),
            _ => self.error("velocity must be between 1 and 127"),
        }
    }

    fn parse_uint(&mut self, what: &str) -> Result<u32, ParseError> {
        let mut digits = String::new();
        while let Some(c) = self.peek().filter(char::is_ascii_digit) {
            digits.push(c);
            self.bump();
        }
        if digits.is_empty() {
            return self.error(format!("expected a number for {what}"));
        }
        match digits.parse() {
            Ok(value) => Ok(value),
            Err(_) => self.error(format!("{what} is too large")),
        }
    }

    fn parse_number(&mut self, what: &str) -> Result<f64, ParseError> {
        let mut text = String::new();
        while let Some(c) = self.peek().filter(|c| c.is_ascii_digit() || *c == '.') {
            text.push(c);
            self.bump();
        }
        match text.parse() {
            Ok(value) => Ok(value),
            Err(_) => self.error(format!("expected a number for {what}")),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn pitches(text: &str) -> Vec<u8> {
        parse(text).unwrap().notes.iter().map(|n| n.pitch).collect()
    }

    fn close(a: f64, b: f64) -> bool {
        (a - b).abs() < 1e-9
    }

    #[test]
    fn pitch_names_use_middle_c_as_c4() {
        assert_eq!(
            pitches("C4 C#4 Db4 B3 Cb4 B#3 A4"),
            [60, 61, 61, 59, 59, 60, 69]
        );
        assert_eq!(pitches("C-1 G9"), [0, 127]);
        assert_eq!(pitches("c4 bb3 b3"), [60, 58, 59]);
    }

    #[test]
    fn octave_is_sticky_and_defaults_to_4() {
        assert_eq!(pitches("C D E C3 D E"), [60, 62, 64, 48, 50, 52]);
        assert_eq!(pitches("oct=2 C"), [36]);
    }

    #[test]
    fn lengths_are_sticky_and_default_to_a_quarter() {
        let seq = parse("tempo=60 C4 D/8 E F/2 r").unwrap();
        let starts: Vec<f64> = seq.notes.iter().map(|n| n.start_secs).collect();
        let expected = [0.0, 1.0, 1.5, 2.0];
        assert!(starts.iter().zip(expected).all(|(a, b)| close(*a, b)));
        assert!(close(seq.notes[3].length_secs, 2.0));
        // The trailing rest reuses the half-note length.
        assert!(close(seq.length_secs, 6.0));
    }

    #[test]
    fn dots_and_ties_extend_lengths() {
        let seq = parse("tempo=60 C/4. D/4.. E/2~/8").unwrap();
        let lengths: Vec<f64> = seq.notes.iter().map(|n| n.length_secs).collect();
        assert!(close(lengths[0], 1.5));
        assert!(close(lengths[1], 1.75));
        assert!(close(lengths[2], 2.5));
    }

    #[test]
    fn tempo_changes_apply_from_that_point() {
        let seq = parse("tempo=120 C/4 tempo=60 D/4").unwrap();
        assert!(close(seq.notes[1].start_secs, 0.5));
        assert!(close(seq.notes[1].length_secs, 1.0));
        assert!(close(seq.length_secs, 1.5));
    }

    #[test]
    fn chords_start_together_and_share_length() {
        let seq = parse("[C4 E G]/2 B3").unwrap();
        assert_eq!(
            seq.notes.iter().map(|n| n.pitch).collect::<Vec<_>>(),
            [60, 64, 67, 59]
        );
        assert!(seq.notes[..3].iter().all(|n| close(n.start_secs, 0.0)));
        assert!(close(seq.notes[3].start_secs, 1.0));
    }

    #[test]
    fn velocity_per_note_per_chord_note_and_sticky() {
        let seq = parse("C@40 D vel=80 E [F G@10]@20").unwrap();
        let vel: Vec<u8> = seq.notes.iter().map(|n| n.velocity).collect();
        assert_eq!(vel, [40, DEFAULT_VELOCITY, 80, 20, 10]);
    }

    #[test]
    fn repeats_expand_and_nest() {
        assert_eq!(pitches("(C D)x3"), [60, 62, 60, 62, 60, 62]);
        assert_eq!(pitches("(C (D)x2)"), [60, 62, 62, 60, 62, 62]);
    }

    #[test]
    fn comments_and_bar_lines_are_ignored() {
        let text = "; intro\ntempo=90 | C4 D ; first bar\n| E F |";
        assert_eq!(pitches(text), [60, 62, 64, 65]);
    }

    #[test]
    fn errors_report_line_and_column() {
        let err = parse("C4 D4\n  X4").unwrap_err();
        assert_eq!((err.line, err.column), (2, 3));
        assert!(parse("C10").is_err());
        assert!(parse("G#9").is_err());
        assert!(parse("oct=9 G A").is_err());
        assert!(parse("Cb-1").is_err());
        assert!(parse("C/0").is_err());
        assert!(parse("C@0").is_err());
        assert!(parse("C@128").is_err());
        assert!(parse("[C/4 E]").is_err());
        assert!(parse("[]").is_err());
        assert!(parse("(C D").is_err());
        assert!(parse("tempo=0").is_err());
        assert!(parse("speed=3").is_err());
        assert!(parse("(C)x0").is_err());
    }

    #[test]
    fn empty_input_is_an_empty_sequence() {
        let seq = parse("  ; nothing\n").unwrap();
        assert!(seq.notes.is_empty());
        assert!(close(seq.length_secs, 0.0));
    }
}
