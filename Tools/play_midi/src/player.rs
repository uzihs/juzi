//! Plays a parsed note sequence on a virtual MIDI output port.

use crate::abc::Sequence;
use crate::poc::{
    note_name, open_virtual_port, wait_for_start, wait_until, CHANNEL, CLIENT_NAME, NOTE_OFF,
    NOTE_ON,
};
use std::error::Error;
use std::sync::mpsc;
use std::time::{Duration, Instant};

pub const PORT_NAME: &str = "play_midi";

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Event {
    /// Offset from the start of the sequence.
    pub at: Duration,
    pub pitch: u8,
    /// `None` for note off.
    pub velocity: Option<u8>,
}

/// Flattens notes into note on/off events. At equal times, note offs come
/// first so repeated pitches are retriggered instead of cut short.
pub fn events(sequence: &Sequence) -> Vec<Event> {
    let mut events: Vec<Event> = sequence
        .notes
        .iter()
        .flat_map(|note| {
            let on = to_micros(note.start_secs);
            let off = to_micros(note.start_secs + note.length_secs);
            [
                Event {
                    at: on,
                    pitch: note.pitch,
                    velocity: Some(note.velocity),
                },
                Event {
                    at: off,
                    pitch: note.pitch,
                    velocity: None,
                },
            ]
        })
        .collect();
    events.sort_by_key(|e| (e.at, e.velocity.is_some()));
    events
}

/// Rounds to whole microseconds so a note off and the next note on that
/// should coincide are not split apart by floating point error.
fn to_micros(secs: f64) -> Duration {
    Duration::from_micros((secs * 1e6).round() as u64)
}

/// Prints the events without opening a MIDI port.
pub fn print(sequence: &Sequence) {
    for event in events(sequence) {
        print_event(event.at, &event);
    }
    println!(
        "{} notes, {:.3}s long",
        sequence.notes.len(),
        sequence.length_secs
    );
}

fn print_event(at: Duration, event: &Event) {
    let name = note_name(event.pitch);
    match event.velocity {
        Some(velocity) => println!(
            "[{:>8.3}s] NOTE ON  {name:<4} (note {}, velocity {velocity})",
            at.as_secs_f64(),
            event.pitch
        ),
        None => println!(
            "[{:>8.3}s] NOTE OFF {name:<4} (note {})",
            at.as_secs_f64(),
            event.pitch
        ),
    }
}

pub fn run(
    sequence: &Sequence,
    looping: bool,
    port_name: &str,
    wait: bool,
) -> Result<(), Box<dyn Error>> {
    let events = events(sequence);
    let length = Duration::from_secs_f64(sequence.length_secs);
    if looping && length.is_zero() {
        return Err("cannot loop an empty sequence".into());
    }

    let mut port = open_virtual_port(port_name)?;
    let (stop_tx, stop_rx) = mpsc::channel();
    ctrlc::set_handler(move || {
        let _ = stop_tx.send(());
    })?;

    println!("Created virtual MIDI port: \"{CLIENT_NAME}:{port_name}\"");
    if wait && wait_for_start(&stop_rx)? {
        port.close();
        return Ok(());
    }
    println!("Press Ctrl+C to stop.\n");

    let start = Instant::now();
    let mut pass_start = start;
    let mut sounding = [0u8; 128];
    let result = 'play: loop {
        for event in &events {
            if wait_until(pass_start + event.at, &stop_rx) {
                break 'play Ok(());
            }
            let index = usize::from(event.pitch);
            let message = match event.velocity {
                Some(velocity) => {
                    sounding[index] = sounding[index].saturating_add(1);
                    [NOTE_ON | CHANNEL, event.pitch, velocity]
                }
                None => {
                    sounding[index] = sounding[index].saturating_sub(1);
                    [NOTE_OFF | CHANNEL, event.pitch, 0]
                }
            };
            if let Err(err) = port.send(&message) {
                break 'play Err(err.into());
            }
            print_event(start.elapsed(), event);
        }
        pass_start += length;
        if !looping {
            // Let a trailing rest finish before exiting.
            wait_until(pass_start, &stop_rx);
            break Ok(());
        }
    };

    for (pitch, count) in (0u8..).zip(sounding) {
        if count > 0 {
            port.send(&[NOTE_OFF | CHANNEL, pitch, 0])?;
        }
    }
    println!("\nStopped. All notes off.");
    port.close();
    result
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::abc::parse;

    #[test]
    fn repeated_pitch_releases_before_retriggering() {
        let seq = parse("L:1/4\nQ:1/4=60\nC C", None).unwrap();
        let e = events(&seq);
        let at_one_second: Vec<_> = e
            .iter()
            .filter(|e| e.at == Duration::from_secs(1))
            .map(|e| e.velocity.is_some())
            .collect();
        assert_eq!(at_one_second, [false, true]);
        assert_eq!(e.len(), 4);
    }

    #[test]
    fn events_are_in_time_order() {
        let seq = parse("[CEG]4 |: D z :|", None).unwrap();
        let e = events(&seq);
        assert!(e.windows(2).all(|w| w[0].at <= w[1].at));
    }
}
