//! Parser for tunes written in ABC notation (a practical subset of ABC 2.1,
//! see `ABC.md`).
//!
//! The tune is parsed into a flat list of elements (notes, rests, tempo and
//! dynamics changes, repeat marks). Repeats are then unrolled into a play
//! order, and the elements are evaluated into timed notes.

use std::collections::HashMap;
use std::fmt;

/// A note with absolute timing, ready to be scheduled.
#[derive(Debug, Clone, PartialEq)]
pub struct Note {
    pub start_secs: f64,
    pub length_secs: f64,
    pub pitch: u8,
    pub velocity: u8,
}

/// The result of parsing a tune.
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

/// Velocity of `!mf!`, used until a dynamic marking says otherwise.
pub const DEFAULT_VELOCITY: u8 = 90;
/// 120 quarter notes per minute: a whole note lasts two seconds.
const DEFAULT_SECS_PER_WHOLE: f64 = 2.0;
const MAX_ENDING: u32 = 16;

/// Parses the first tune in `text`, or the tune with `X:<number>`.
///
/// Header fields are optional, so a bare line of notes such as `CDEF GABc`
/// is a valid tune.
pub fn parse(text: &str, number: Option<u32>) -> Result<Sequence, ParseError> {
    let elements = Parser::default().parse(text, number)?;
    Ok(evaluate(&elements, &play_order(&elements)))
}

// ---------------------------------------------------------------------------
// Elements

#[derive(Debug, Clone, PartialEq)]
enum Element {
    /// A note or chord. Lengths are in whole notes.
    Notes {
        pitches: Vec<(u8, bool)>,
        length: f64,
    },
    Rest(f64),
    Tempo {
        secs_per_whole: f64,
    },
    Velocity(u8),
    RepeatStart,
    RepeatEnd,
    /// `||`, `|]` or `[|`.
    SectionEnd,
    /// Start of a numbered ending such as `[1` or `:|2`.
    Ending(Vec<u32>),
}

// ---------------------------------------------------------------------------
// Repeats and evaluation

/// Unrolls `|: :|` repeats and numbered endings into element indices.
fn play_order(elements: &[Element]) -> Vec<usize> {
    let mut order = Vec::new();
    let mut start = 0;
    let mut pass = 1;
    let mut passes = 2;
    let mut i = 0;
    while i < elements.len() {
        match &elements[i] {
            Element::RepeatStart => {
                start = i + 1;
                pass = 1;
                passes = 2;
            }
            Element::SectionEnd => {
                pass = 1;
                passes = 2;
            }
            Element::Ending(numbers) => {
                if numbers.contains(&pass) {
                    let last = numbers.iter().copied().max().unwrap_or(1);
                    passes = passes.max(last + 1);
                } else {
                    // Skip this ending, including its `:|`, up to the next one.
                    i += 1;
                    while i < elements.len() {
                        match elements[i] {
                            Element::Ending(_) | Element::RepeatStart | Element::SectionEnd => {
                                break
                            }
                            Element::RepeatEnd => start = i + 1,
                            _ => {}
                        }
                        i += 1;
                    }
                    continue;
                }
            }
            Element::RepeatEnd => {
                if pass < passes {
                    pass += 1;
                    i = start;
                    continue;
                }
                start = i + 1;
                pass = 1;
                passes = 2;
            }
            _ => order.push(i),
        }
        i += 1;
    }
    order
}

fn evaluate(elements: &[Element], order: &[usize]) -> Sequence {
    let mut notes: Vec<Note> = Vec::new();
    let mut time = 0.0;
    let mut secs_per_whole = DEFAULT_SECS_PER_WHOLE;
    let mut velocity = DEFAULT_VELOCITY;
    // Tied notes waiting for their continuation: (pitch, index into `notes`).
    let mut ties: Vec<(u8, usize)> = Vec::new();

    for &index in order {
        match &elements[index] {
            Element::Notes { pitches, length } => {
                let length_secs = length * secs_per_whole;
                let mut next_ties = Vec::new();
                for &(pitch, tied) in pitches {
                    let continued = ties.iter().find(|(p, _)| *p == pitch).map(|&(_, n)| n);
                    let note = if let Some(n) = continued {
                        notes[n].length_secs += length_secs;
                        n
                    } else {
                        notes.push(Note {
                            start_secs: time,
                            length_secs,
                            pitch,
                            velocity,
                        });
                        notes.len() - 1
                    };
                    if tied {
                        next_ties.push((pitch, note));
                    }
                }
                ties = next_ties;
                time += length_secs;
            }
            Element::Rest(length) => {
                ties.clear();
                time += length * secs_per_whole;
            }
            Element::Tempo {
                secs_per_whole: secs,
            } => secs_per_whole = *secs,
            Element::Velocity(v) => velocity = *v,
            _ => {}
        }
    }

    notes.sort_by(|a, b| a.start_secs.total_cmp(&b.start_secs));
    Sequence {
        notes,
        length_secs: time,
    }
}

// ---------------------------------------------------------------------------
// Parsing

/// Semitones above C for C D E F G A B.
const LETTER_SEMITONES: [i32; 7] = [0, 2, 4, 5, 7, 9, 11];
/// Position on the circle of fifths for C D E F G A B.
const LETTER_FIFTHS: [i32; 7] = [0, 2, 4, -1, 1, 3, 5];
/// Letters in the order sharps are added to a key signature (F C G D A E B).
const SHARP_ORDER: [usize; 7] = [3, 0, 4, 1, 5, 2, 6];

#[derive(Default)]
struct Parser {
    elements: Vec<Element>,
    /// Accidental for each letter (C..B) from the key signature.
    key: [i32; 7],
    /// Accidentals written earlier in the bar, by (letter, octave).
    bar_accidentals: HashMap<(usize, i32), i32>,
    unit: Option<f64>,
    meter: Option<Meter>,
    voice: Option<String>,
    /// Length factor for the next note, set by `>` and `<`.
    broken: Option<f64>,
    /// Notes left in the current tuplet and their length factor.
    tuplet: Option<(u32, f64)>,
    line: usize,
}

#[derive(Debug, Clone, Copy)]
struct Meter {
    /// Bar length in whole notes.
    bar: f64,
    numerator: u32,
}

/// A cursor over one line of the tune body.
struct Line<'a> {
    chars: &'a [char],
    pos: usize,
}

impl Line<'_> {
    fn peek(&self) -> Option<char> {
        self.chars.get(self.pos).copied()
    }

    fn peek_at(&self, offset: usize) -> Option<char> {
        self.chars.get(self.pos + offset).copied()
    }

    fn bump(&mut self) -> Option<char> {
        let c = self.peek()?;
        self.pos += 1;
        Some(c)
    }

    fn eat(&mut self, c: char) -> bool {
        if self.peek() == Some(c) {
            self.pos += 1;
            true
        } else {
            false
        }
    }

    fn number(&mut self) -> Option<u32> {
        let start = self.pos;
        while self.peek().is_some_and(|c| c.is_ascii_digit()) {
            self.pos += 1;
        }
        let digits: String = self.chars[start..self.pos].iter().collect();
        digits.parse().ok()
    }

    /// Consumes everything up to and including `close`.
    fn skip_past(&mut self, close: char) -> Option<String> {
        let start = self.pos;
        let end = self.chars[start..].iter().position(|&c| c == close)? + start;
        self.pos = end + 1;
        Some(self.chars[start..end].iter().collect())
    }
}

impl Parser {
    fn error<T>(&self, column: usize, message: impl Into<String>) -> Result<T, ParseError> {
        Err(ParseError {
            line: self.line,
            column,
            message: message.into(),
        })
    }

    fn parse(mut self, text: &str, number: Option<u32>) -> Result<Vec<Element>, ParseError> {
        let mut in_tune = number.is_none();
        let mut has_header = false;
        let mut in_body = false;
        let mut found = false;

        for (index, raw) in text.lines().enumerate() {
            self.line = index + 1;
            if raw.starts_with("%%") {
                continue;
            }
            let line = strip_comment(raw);
            let trimmed = line.trim();

            if let Some(value) = trimmed.strip_prefix("X:") {
                if found {
                    break; // the next tune starts
                }
                in_tune = number.is_none_or(|n| value.trim().parse() == Ok(n));
                has_header = true;
                found = in_tune;
                continue;
            }
            if !in_tune {
                continue;
            }
            if trimmed.is_empty() {
                // In a file with headers, a blank line ends the tune.
                if has_header && in_body {
                    break;
                }
                continue;
            }
            found = true;
            if let Some((field, value)) = field_line(trimmed) {
                self.field(field, value, 1)?;
                if field == 'K' {
                    in_body = true;
                }
                continue;
            }
            in_body = true;
            let chars: Vec<char> = line.chars().collect();
            self.body(&mut Line {
                chars: &chars,
                pos: 0,
            })?;
        }

        if let Some(n) = number.filter(|_| !found) {
            return Err(ParseError {
                line: 1,
                column: 1,
                message: format!("no tune with X:{n}"),
            });
        }
        Ok(self.elements)
    }

    /// Unit note length (`L:`). When unset, the default is taken from the
    /// meter as ABC specifies, and fixed from the first note on.
    fn unit(&mut self) -> f64 {
        let unit = self.default_unit();
        *self.unit.get_or_insert(unit)
    }

    fn default_unit(&self) -> f64 {
        match self.unit {
            Some(unit) => unit,
            None if self.meter.is_some_and(|m| m.bar < 0.75) => 1.0 / 16.0,
            None => 1.0 / 8.0,
        }
    }

    fn field(&mut self, field: char, value: &str, column: usize) -> Result<(), ParseError> {
        match field {
            'L' => match parse_fraction(value) {
                Some(unit) if unit > 0.0 => self.unit = Some(unit),
                _ => return self.error(column, format!("bad unit note length 'L:{value}'")),
            },
            'M' => match parse_meter(value) {
                Ok(meter) => self.meter = meter,
                Err(message) => return self.error(column, message),
            },
            'Q' => match parse_tempo(value, self.default_unit()) {
                Ok(Some(secs_per_whole)) => {
                    self.elements.push(Element::Tempo { secs_per_whole });
                }
                Ok(None) => {}
                Err(message) => return self.error(column, message),
            },
            'K' => match parse_key(value) {
                Ok(key) => {
                    self.key = key;
                    self.bar_accidentals.clear();
                }
                Err(message) => return self.error(column, message),
            },
            'V' => {
                let id = value.split_whitespace().next().unwrap_or("").to_owned();
                match &self.voice {
                    Some(voice) if *voice != id => {
                        return self.error(column, "multiple voices (V:) are not supported");
                    }
                    _ => self.voice = Some(id),
                }
            }
            // Title, composer, lyrics, parts and other fields don't affect playback.
            _ => {}
        }
        Ok(())
    }

    fn body(&mut self, line: &mut Line) -> Result<(), ParseError> {
        while let Some(c) = line.peek() {
            let column = line.pos + 1;
            match c {
                ' ' | '\t' | '`' | '\\' | '$' | ')' => {
                    line.bump();
                }
                // Spacer, and decorations that don't change pitch or timing.
                'y' | '.' | '~' | 'H' | 'L' | 'M' | 'O' | 'P' | 'S' | 'T' | 'u' | 'v' => {
                    line.bump();
                }
                '"' => {
                    line.bump();
                    if line.skip_past('"').is_none() {
                        return self.error(column, "missing closing '\"'");
                    }
                }
                '{' => {
                    // Grace notes take no time; they are not played.
                    line.bump();
                    if line.skip_past('}').is_none() {
                        return self.error(column, "missing closing '}'");
                    }
                }
                '!' | '+' => {
                    line.bump();
                    let Some(name) = line.skip_past(c) else {
                        return self.error(column, format!("missing closing '{c}'"));
                    };
                    if let Some(velocity) = dynamic_velocity(&name) {
                        self.elements.push(Element::Velocity(velocity));
                    }
                }
                '(' => {
                    line.bump();
                    if line.peek().is_some_and(|c| c.is_ascii_digit()) {
                        self.tuplet(line, column)?;
                    }
                }
                '[' => self.bracket(line, column)?,
                '|' | ':' => self.bar(line, column)?,
                '-' => {
                    line.bump();
                    match self.elements.last_mut() {
                        Some(Element::Notes { pitches, .. }) => {
                            pitches.iter_mut().for_each(|p| p.1 = true);
                        }
                        _ => return self.error(column, "a tie '-' must follow a note"),
                    }
                }
                '>' | '<' => self.broken_rhythm(line, column)?,
                '^' | '_' | '=' | 'A'..='G' | 'a'..='g' => {
                    let (pitch, multiplier, tied) = self.note(line)?;
                    let length = multiplier * self.unit();
                    self.push_timed(Element::Notes {
                        pitches: vec![(pitch, tied)],
                        length,
                    });
                }
                'z' | 'x' => {
                    line.bump();
                    let length = parse_length(line) * self.unit();
                    self.push_timed(Element::Rest(length));
                }
                'Z' | 'X' => {
                    line.bump();
                    let bars = line.number().unwrap_or(1);
                    let Some(meter) = self.meter else {
                        return self.error(column, "a multi-bar rest needs a meter (M:)");
                    };
                    self.elements
                        .push(Element::Rest(f64::from(bars) * meter.bar));
                }
                '&' => return self.error(column, "voice overlay '&' is not supported"),
                _ => return self.error(column, format!("unexpected '{c}'")),
            }
        }
        Ok(())
    }

    /// Pushes a note, chord or rest, applying broken rhythm and tuplets.
    fn push_timed(&mut self, mut element: Element) {
        let mut factor = self.broken.take().unwrap_or(1.0);
        if let Some((remaining, tuplet_factor)) = self.tuplet {
            factor *= tuplet_factor;
            self.tuplet = (remaining > 1).then_some((remaining - 1, tuplet_factor));
        }
        match &mut element {
            Element::Notes { length, .. } | Element::Rest(length) => *length *= factor,
            _ => {}
        }
        self.elements.push(element);
    }

    /// Parses one note: accidentals, letter, octave marks, length and tie.
    /// Returns the MIDI pitch, the length as a multiple of `L:`, and the tie.
    fn note(&mut self, line: &mut Line) -> Result<(u8, f64, bool), ParseError> {
        let column = line.pos + 1;
        let mut accidental = None;
        loop {
            match line.peek() {
                Some('^') => *accidental.get_or_insert(0) += 1,
                Some('_') => *accidental.get_or_insert(0) -= 1,
                Some('=') => accidental = Some(0),
                _ => break,
            }
            line.bump();
        }
        let letter_char = match line.bump() {
            Some(c @ ('A'..='G' | 'a'..='g')) => c,
            _ => return self.error(column, "expected a note letter after the accidental"),
        };
        let letter = match letter_char.to_ascii_uppercase() {
            'C' => 0,
            'D' => 1,
            'E' => 2,
            'F' => 3,
            'G' => 4,
            'A' => 5,
            _ => 6,
        };
        // `C` is middle C (C4 = MIDI 60) and `c` the octave above.
        let mut octave = if letter_char.is_ascii_uppercase() {
            4
        } else {
            5
        };
        loop {
            match line.peek() {
                Some('\'') => octave += 1,
                Some(',') => octave -= 1,
                _ => break,
            }
            line.bump();
        }

        let offset = if let Some(acc) = accidental {
            self.bar_accidentals.insert((letter, octave), acc);
            acc
        } else {
            self.bar_accidentals
                .get(&(letter, octave))
                .copied()
                .unwrap_or(self.key[letter])
        };
        let value = (octave + 1) * 12 + LETTER_SEMITONES[letter] + offset;
        let Ok(pitch @ 0..=127) = u8::try_from(value) else {
            return self.error(
                column,
                format!("note is outside the MIDI range (got {value})"),
            );
        };
        let multiplier = parse_length(line);
        let tied = line.eat('-');
        Ok((pitch, multiplier, tied))
    }

    /// `[` starts a chord, an inline field `[K:G]`, an ending `[1`, or `[|`.
    fn bracket(&mut self, line: &mut Line, column: usize) -> Result<(), ParseError> {
        match (line.peek_at(1), line.peek_at(2)) {
            (Some(field), Some(':')) if field.is_ascii_alphabetic() => {
                line.pos += 3;
                let Some(value) = line.skip_past(']') else {
                    return self.error(column, "missing closing ']' on inline field");
                };
                self.field(field, value.trim(), column)
            }
            (Some(c), _) if c.is_ascii_digit() => {
                line.bump();
                self.ending(line, column)
            }
            (Some('|'), _) => {
                line.bump();
                self.bar(line, column)
            }
            _ => self.chord(line, column),
        }
    }

    fn chord(&mut self, line: &mut Line, column: usize) -> Result<(), ParseError> {
        line.bump(); // '['
        let mut pitches = Vec::new();
        let mut first_multiplier = None;
        loop {
            match line.peek() {
                Some(']') => {
                    line.bump();
                    break;
                }
                Some(' ' | '.' | '~' | 'H' | 'L' | 'M' | 'O' | 'P' | 'S' | 'T' | 'u' | 'v') => {
                    line.bump();
                }
                Some('^' | '_' | '=' | 'A'..='G' | 'a'..='g') => {
                    let (pitch, multiplier, tied) = self.note(line)?;
                    first_multiplier.get_or_insert(multiplier);
                    pitches.push((pitch, tied));
                }
                Some(c) => {
                    return self.error(line.pos + 1, format!("unexpected '{c}' in chord"));
                }
                None => return self.error(column, "missing closing ']' on chord"),
            }
        }
        let Some(first_multiplier) = first_multiplier else {
            return self.error(column, "empty chord");
        };
        let length = first_multiplier * parse_length(line) * self.unit();
        if line.eat('-') {
            pitches.iter_mut().for_each(|p| p.1 = true);
        }
        self.push_timed(Element::Notes { pitches, length });
        Ok(())
    }

    /// Bar lines, including repeats such as `|:`, `:|`, `::` and `:|2`.
    fn bar(&mut self, line: &mut Line, column: usize) -> Result<(), ParseError> {
        let start = line.pos;
        while let Some(c) = line.peek() {
            let after_pipe = start < line.pos && line.chars[line.pos - 1] == '|';
            if c == '|' || c == ':' || (c == ']' && after_pipe) {
                line.bump();
            } else {
                break;
            }
        }
        let text: String = line.chars[start..line.pos].iter().collect();
        self.bar_accidentals.clear();

        let Some(first_pipe) = text.find('|') else {
            if text.len() < 2 {
                return self.error(column, format!("unexpected '{text}'"));
            }
            // `::` ends one repeat and starts the next.
            self.elements.push(Element::RepeatEnd);
            self.elements.push(Element::RepeatStart);
            return Ok(());
        };
        let last_pipe = text.rfind('|').unwrap_or(first_pipe);
        let ends_repeat = first_pipe > 0;
        let starts_repeat = text[last_pipe..].contains(':');
        if ends_repeat {
            self.elements.push(Element::RepeatEnd);
        }
        if !ends_repeat && !starts_repeat && (text.contains("||") || text.ends_with(']')) {
            self.elements.push(Element::SectionEnd);
        }
        if starts_repeat {
            self.elements.push(Element::RepeatStart);
        }
        if line.peek().is_some_and(|c| c.is_ascii_digit()) {
            self.ending(line, column)?;
        }
        Ok(())
    }

    /// Ending numbers such as `1`, `1,3` or `1-3`.
    fn ending(&mut self, line: &mut Line, column: usize) -> Result<(), ParseError> {
        let mut numbers = Vec::new();
        loop {
            let Some(first) = line.number() else {
                return self.error(column, "expected an ending number");
            };
            let last = if line.peek() == Some('-')
                && line.peek_at(1).is_some_and(|c| c.is_ascii_digit())
            {
                line.bump();
                line.number().unwrap_or(first)
            } else {
                first
            };
            if first == 0 || last < first || last > MAX_ENDING {
                return self.error(column, format!("ending numbers must be 1..={MAX_ENDING}"));
            }
            numbers.extend(first..=last);
            if !(line.peek() == Some(',') && line.peek_at(1).is_some_and(|c| c.is_ascii_digit())) {
                break;
            }
            line.bump();
        }
        self.elements.push(Element::Ending(numbers));
        Ok(())
    }

    /// `(p`, `(p:q` or `(p:q:r`: the next r notes take the time of q.
    fn tuplet(&mut self, line: &mut Line, column: usize) -> Result<(), ParseError> {
        let p = line.number().unwrap_or(0);
        if !(2..=9).contains(&p) {
            return self.error(column, "tuplets must be (2 to (9");
        }
        let compound = self
            .meter
            .is_some_and(|m| m.numerator % 3 == 0 && m.numerator > 3);
        let mut q = match p {
            2 | 4 | 8 => 3,
            3 | 6 => 2,
            _ if compound => 3,
            _ => 2,
        };
        let mut r = p;
        if line.eat(':') {
            q = line.number().unwrap_or(q);
            if line.eat(':') {
                r = line.number().unwrap_or(r);
            }
        }
        if q == 0 || r == 0 {
            return self.error(column, "tuplet values must be positive");
        }
        self.tuplet = Some((r, f64::from(q) / f64::from(p)));
        Ok(())
    }

    /// `A>B` makes A dotted and B half; `A<B` the reverse. `>>` and `>>>` go further.
    fn broken_rhythm(&mut self, line: &mut Line, column: usize) -> Result<(), ParseError> {
        let symbol = line.peek();
        let mut count = 0;
        while line.peek() == symbol {
            line.bump();
            count += 1;
        }
        let short = 0.5_f64.powi(count);
        let long = 2.0 - short;
        let (previous, next) = if symbol == Some('>') {
            (long, short)
        } else {
            (short, long)
        };
        match self.elements.last_mut() {
            Some(Element::Notes { length, .. } | Element::Rest(length)) => *length *= previous,
            _ => return self.error(column, "broken rhythm must follow a note"),
        }
        self.broken = Some(next);
        Ok(())
    }
}

/// Removes a `%` comment, keeping an escaped `\%`.
fn strip_comment(line: &str) -> &str {
    let mut previous = None;
    for (i, c) in line.char_indices() {
        if c == '%' && previous != Some('\\') {
            return &line[..i];
        }
        previous = Some(c);
    }
    line
}

/// Splits `K:G` style field lines into the field letter and its value.
fn field_line(line: &str) -> Option<(char, &str)> {
    let mut chars = line.chars();
    let field = chars.next().filter(char::is_ascii_alphabetic)?;
    (chars.next() == Some(':')).then(|| (field, line[2..].trim()))
}

/// A length multiplier after a note: `2`, `/2`, `3/2`, `/`, `//`.
fn parse_length(line: &mut Line) -> f64 {
    let mut length = line.number().map_or(1.0, f64::from);
    while line.eat('/') {
        match line.number() {
            Some(d) if d > 0 => length /= f64::from(d),
            _ => length /= 2.0,
        }
    }
    length
}

fn parse_fraction(text: &str) -> Option<f64> {
    let text = text.trim();
    match text.split_once('/') {
        Some((n, d)) => {
            let n: f64 = n.trim().parse().ok()?;
            let d: f64 = d.trim().parse().ok()?;
            (d > 0.0).then_some(n / d)
        }
        None => text.parse().ok(),
    }
}

fn parse_meter(text: &str) -> Result<Option<Meter>, String> {
    let text = text.trim();
    let meter = |numerator, denominator: u32| Meter {
        bar: f64::from(numerator) / f64::from(denominator),
        numerator,
    };
    match text {
        "" | "none" => return Ok(None),
        "C" => return Ok(Some(meter(4, 4))),
        "C|" => return Ok(Some(meter(2, 2))),
        _ => {}
    }
    let bad = || format!("bad meter 'M:{text}'");
    let (numerator, denominator) = text.split_once('/').ok_or_else(bad)?;
    // Complex meters such as `2+3/8` add up their numerators.
    let mut sum = 0u32;
    for part in numerator.trim_matches(|c| c == '(' || c == ')').split('+') {
        sum += part.trim().parse::<u32>().map_err(|_| bad())?;
    }
    let denominator: u32 = denominator.trim().parse().map_err(|_| bad())?;
    if sum == 0 || denominator == 0 {
        return Err(bad());
    }
    Ok(Some(meter(sum, denominator)))
}

/// `Q:1/4=120`, `Q:"Allegro" 3/8=60`, or the older `Q:120` (in units of `L:`).
/// Returns seconds per whole note, or `None` for a text-only tempo.
fn parse_tempo(text: &str, unit: f64) -> Result<Option<f64>, String> {
    let mut plain = String::new();
    let mut in_quote = false;
    for c in text.chars() {
        if c == '"' {
            in_quote = !in_quote;
        } else if !in_quote {
            plain.push(c);
        }
    }
    let plain = plain.trim();
    if plain.is_empty() {
        return Ok(None);
    }
    let bad = || format!("bad tempo 'Q:{text}'");
    let (beat, bpm) = match plain.split_once('=') {
        Some((beats, bpm)) => {
            let mut beat = 0.0;
            for part in beats.split_whitespace() {
                beat += parse_fraction(part).ok_or_else(bad)?;
            }
            (beat, bpm.trim().parse::<f64>().map_err(|_| bad())?)
        }
        None => (unit, plain.parse::<f64>().map_err(|_| bad())?),
    };
    if beat <= 0.0 || !(1.0..=1000.0).contains(&bpm) {
        return Err(bad());
    }
    Ok(Some(60.0 / (bpm * beat)))
}

/// Key signatures such as `G`, `Bbm`, `F#mix`, `D dorian`, `none` and `D ^c`.
fn parse_key(text: &str) -> Result<[i32; 7], String> {
    let bad = || format!("unknown key 'K:{text}'");
    // Clef and other `name=value` settings don't affect pitch.
    let mut tokens = text
        .split_whitespace()
        .filter(|t| !t.contains('='))
        .peekable();
    let mut key = [0; 7];

    if let Some(token) = tokens.next_if(|t| t.starts_with(|c: char| ('A'..='G').contains(&c))) {
        let mut chars = token.chars();
        let letter = "CDEFGAB".find(chars.next().unwrap_or('C')).unwrap_or(0);
        let mut rest = chars.as_str();
        let mut fifths = LETTER_FIFTHS[letter];
        if let Some(r) = rest.strip_prefix('#') {
            fifths += 7;
            rest = r;
        } else if let Some(r) = rest.strip_prefix('b') {
            fifths -= 7;
            rest = r;
        }
        let mut mode = rest.to_ascii_lowercase();
        if mode.is_empty() {
            if let Some(word) = tokens.next_if(|t| mode_offset(&t.to_ascii_lowercase()).is_some()) {
                mode = word.to_ascii_lowercase();
            }
        }
        fifths += mode_offset(&mode).ok_or_else(bad)?;
        if !(-7..=7).contains(&fifths) {
            return Err(bad());
        }
        let count = usize::try_from(fifths.unsigned_abs()).unwrap_or(0);
        if fifths > 0 {
            SHARP_ORDER[..count].iter().for_each(|&l| key[l] = 1);
        } else {
            SHARP_ORDER
                .iter()
                .rev()
                .take(count)
                .for_each(|&l| key[l] = -1);
        }
    }

    // Explicit accidentals (`^f _b =c`); words such as `none` or a clef name are ignored.
    for token in tokens {
        let accidental = match token.chars().next() {
            Some('^') => token.chars().take_while(|&c| c == '^').count(),
            Some('_') => token.chars().take_while(|&c| c == '_').count(),
            Some('=') => 0,
            _ => continue,
        };
        let sign = if token.starts_with('_') { -1 } else { 1 };
        let letter = token
            .chars()
            .last()
            .and_then(|c| "CDEFGAB".find(c.to_ascii_uppercase()))
            .ok_or_else(bad)?;
        key[letter] = sign * i32::try_from(accidental).unwrap_or(0);
    }
    Ok(key)
}

fn mode_offset(mode: &str) -> Option<i32> {
    if mode == "m" {
        return Some(-3);
    }
    let prefix = mode.get(..3).unwrap_or(mode);
    match prefix {
        "" | "maj" | "ion" => Some(0),
        "min" | "aeo" => Some(-3),
        "mix" => Some(-1),
        "dor" => Some(-2),
        "phr" => Some(-4),
        "lyd" => Some(1),
        "loc" => Some(-5),
        _ => None,
    }
}

/// MIDI velocity for dynamics decorations such as `!p!` and `!ff!`.
fn dynamic_velocity(name: &str) -> Option<u8> {
    Some(match name {
        "pppp" => 20,
        "ppp" => 30,
        "pp" => 45,
        "p" => 60,
        "mp" => 75,
        "mf" => 90,
        "f" => 105,
        "ff" => 120,
        "fff" | "ffff" => 127,
        _ => return None,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn tune(text: &str) -> Sequence {
        parse(text, None).unwrap()
    }

    fn pitches(text: &str) -> Vec<u8> {
        tune(text).notes.iter().map(|n| n.pitch).collect()
    }

    /// Note lengths in seconds at the default tempo (a quarter is 0.5 s).
    fn lengths(text: &str) -> Vec<f64> {
        tune(text).notes.iter().map(|n| n.length_secs).collect()
    }

    fn close(a: &[f64], b: &[f64]) -> bool {
        a.len() == b.len() && a.iter().zip(b).all(|(x, y)| (x - y).abs() < 1e-9)
    }

    #[test]
    fn letters_and_octave_marks_use_middle_c_as_c() {
        assert_eq!(pitches("C D E F G A B c"), [60, 62, 64, 65, 67, 69, 71, 72]);
        assert_eq!(pitches("C, C,, c' c''"), [48, 36, 84, 96]);
    }

    #[test]
    fn accidentals_last_until_the_bar_line() {
        assert_eq!(
            pitches("^C C _D =D | C ^^C __E"),
            [61, 61, 61, 62, 60, 62, 62]
        );
        // An accidental only applies to the same octave.
        assert_eq!(pitches("^C c"), [61, 72]);
    }

    #[test]
    fn key_signatures_apply_to_every_octave() {
        assert_eq!(pitches("K:G\nF f =F"), [66, 78, 65]);
        assert_eq!(pitches("K:Bb\nB E A"), [70, 63, 69]);
        assert_eq!(pitches("K:Am\nG"), [67]);
        assert_eq!(pitches("K:E dorian\nC G"), [61, 67]);
        assert_eq!(pitches("K:F#m\nF C G"), [66, 61, 68]);
        assert_eq!(pitches("K:C# clef=bass\nB E"), [72, 65]);
        assert_eq!(pitches("K:D _c ^g\nF C G"), [66, 59, 68]);
        assert_eq!(pitches("K:G\nF [K:F] B F"), [66, 70, 65]);
    }

    #[test]
    fn lengths_multiply_the_unit_note_length() {
        // Default L:1/8 is 0.25 s at 120 quarter notes per minute.
        assert!(close(
            &lengths("C C2 C/2 C/ C// C3/2 C4"),
            &[0.25, 0.5, 0.125, 0.125, 0.0625, 0.375, 1.0]
        ));
        assert!(close(&lengths("L:1/4\nC C2"), &[0.5, 1.0]));
        // Meters shorter than 3/4 default to L:1/16.
        assert!(close(&lengths("M:2/4\nC"), &[0.125]));
        // A tempo in the header does not fix the unit before the meter is known.
        assert!(close(&lengths("Q:1/4=120\nM:2/4\nC"), &[0.125]));
    }

    #[test]
    fn tempo_sets_beats_per_minute() {
        assert!(close(&lengths("L:1/4\nQ:1/4=60\nC"), &[1.0]));
        assert!(close(&lengths("L:1/8\nQ:3/8=40\nC3"), &[1.5]));
        assert!(close(&lengths("L:1/4\nQ:\"Allegro\" 1/2=60\nC"), &[0.5]));
        let seq = tune("L:1/4\nC [Q:1/4=60] C");
        assert!((seq.notes[1].start_secs - 0.5).abs() < 1e-9);
        assert!((seq.length_secs - 1.5).abs() < 1e-9);
    }

    #[test]
    fn rests_take_time() {
        let seq = tune("L:1/4\nC z D x2 | [M:4/4] Z2 E");
        let starts: Vec<f64> = seq.notes.iter().map(|n| n.start_secs).collect();
        assert!(close(&starts, &[0.0, 1.0, 6.5]));
    }

    #[test]
    fn chords_start_together_and_take_the_first_note_length() {
        let seq = tune("L:1/4\n[CEG]2 [C2E2]/2 B,");
        assert_eq!(
            seq.notes.iter().map(|n| n.pitch).collect::<Vec<_>>(),
            [60, 64, 67, 60, 64, 59]
        );
        assert!(seq.notes[..3].iter().all(|n| n.start_secs == 0.0));
        assert!((seq.notes[3].start_secs - 1.0).abs() < 1e-9);
        assert!((seq.notes[5].start_secs - 1.5).abs() < 1e-9);
    }

    #[test]
    fn ties_join_notes_across_bar_lines() {
        assert!(close(&lengths("C2-C2 D"), &[1.0, 0.25]));
        assert!(close(&lengths("C2-|C D"), &[0.75, 0.25]));
        assert!(close(&lengths("[CE]-[CE] [C-E]C"), &[0.5, 0.5, 0.5, 0.25]));
        // A tie to a different pitch starts a new note.
        assert!(close(&lengths("C-D"), &[0.25, 0.25]));
    }

    #[test]
    fn broken_rhythm_dots_one_note_and_halves_the_other() {
        assert!(close(
            &lengths("C>D C<D C>>D"),
            &[0.375, 0.125, 0.125, 0.375, 0.4375, 0.0625]
        ));
    }

    #[test]
    fn tuplets_fit_notes_into_the_time_of_others() {
        assert!(close(
            &lengths("(3CDE F"),
            &[1.0 / 6.0, 1.0 / 6.0, 1.0 / 6.0, 0.25]
        ));
        assert!(close(
            &lengths("(3:2:2C2D C"),
            &[1.0 / 3.0, 1.0 / 6.0, 0.25]
        ));
        // In compound meter (5 takes the time of 3.
        assert!(close(&lengths("M:6/8\nL:1/8\n(5CDEFG"), &[0.15; 5]));
    }

    #[test]
    fn repeats_play_twice() {
        assert_eq!(pitches("|: C D :| E"), [60, 62, 60, 62, 64]);
        assert_eq!(pitches("C D :| E"), [60, 62, 60, 62, 64]);
        assert_eq!(pitches("|: C :: D :|"), [60, 60, 62, 62]);
        assert_eq!(pitches("C |: D :| E |: F :|"), [60, 62, 62, 64, 65, 65]);
    }

    #[test]
    fn numbered_endings_choose_the_bars_for_each_pass() {
        assert_eq!(pitches("|: C |1 D :|2 E |]"), [60, 62, 60, 64]);
        assert_eq!(pitches("|: C [1 D :| [2 E |] F"), [60, 62, 60, 64, 65]);
        assert_eq!(pitches("|: C [1,2 D :| [3 E |]"), [60, 62, 60, 62, 60, 64]);
        assert_eq!(
            pitches("|: C |1 D :|2 E |: F |1 G :|2 A |]"),
            [60, 62, 60, 64, 65, 67, 65, 69]
        );
    }

    #[test]
    fn dynamics_set_velocity() {
        let seq = tune("C !p! D +ff+ E !trill! F");
        let v: Vec<u8> = seq.notes.iter().map(|n| n.velocity).collect();
        assert_eq!(v, [DEFAULT_VELOCITY, 60, 120, 120]);
    }

    #[test]
    fn decorations_chord_symbols_grace_notes_and_comments_are_skipped() {
        let text = "%%MIDI program 1\n\"Am\" ~A {g}B .c (de) | % comment\nT:Title\nw: la la\nf\\";
        assert_eq!(pitches(text), [69, 71, 72, 74, 76, 77]);
    }

    #[test]
    fn headers_end_at_k_and_a_blank_line_ends_the_tune() {
        let text = "X:1\nT:First\nM:4/4\nL:1/4\nK:G\nF G |\n\nX:2\nT:Second\nK:C\nC\n";
        assert_eq!(pitches(text), [66, 67]);
        let second = parse(text, Some(2)).unwrap();
        assert_eq!(
            second.notes.iter().map(|n| n.pitch).collect::<Vec<_>>(),
            [60]
        );
        assert!(parse(text, Some(3)).is_err());
    }

    #[test]
    fn errors_report_line_and_column() {
        let err = parse("C D\n  E & F", None).unwrap_err();
        assert_eq!((err.line, err.column), (2, 5));
        for bad in [
            "C''''''",
            "C,,,,,,",
            "[]",
            "[CE",
            "\"Am C",
            "!p C",
            "K:Gx",
            "K:B#",
            "M:x/4",
            "Q:1/4=0",
            "L:0",
            "> C",
            "- C",
            "Z",
            "(1C",
            "[0 C",
            "V:1\nC\nV:2\nD",
            "C ? D",
        ] {
            assert!(parse(bad, None).is_err(), "{bad:?} should not parse");
        }
    }

    #[test]
    fn empty_input_is_an_empty_tune() {
        let seq = tune("% nothing\n");
        assert!(seq.notes.is_empty());
        assert_eq!(seq.length_secs, 0.0);
    }
}
