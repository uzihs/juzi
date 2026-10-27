//! Proof of concept: a virtual MIDI output port that loops a single note.

use std::error::Error;
use std::sync::mpsc;
use std::time::{Duration, Instant};

pub const CLIENT_NAME: &str = "play_midi";
const PORT_NAME: &str = "play_midi POC";

const BPM: f64 = 90.0;
pub const CHANNEL: u8 = 0; // MIDI channel 1
const NOTE: u8 = 48; // C3 (middle C = 60 = C4, matching the Juzi keyboard)
const VELOCITY: u8 = 100;

pub const NOTE_ON: u8 = 0x90;
pub const NOTE_OFF: u8 = 0x80;

fn quarter_note(bpm: f64) -> Duration {
    Duration::from_secs_f64(60.0 / bpm)
}

pub fn note_name(note: u8) -> String {
    const NAMES: [&str; 12] = [
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B",
    ];
    let octave = i32::from(note / 12) - 1;
    format!("{}{octave}", NAMES[usize::from(note % 12)])
}

#[cfg(unix)]
pub fn open_virtual_port(port_name: &str) -> Result<midir::MidiOutputConnection, Box<dyn Error>> {
    use midir::os::unix::VirtualOutput;

    let output = midir::MidiOutput::new(CLIENT_NAME).map_err(|err| {
        if cfg!(target_os = "linux") {
            format!(
                "{err} (is the ALSA sequencer available? check /dev/snd/seq or `modprobe snd-seq`)"
            )
        } else {
            err.to_string()
        }
    })?;
    Ok(output.create_virtual(port_name)?)
}

#[cfg(not(unix))]
pub fn open_virtual_port(_port_name: &str) -> Result<midir::MidiOutputConnection, Box<dyn Error>> {
    Err("virtual MIDI ports are only supported on Linux (ALSA) and macOS (CoreMIDI)".into())
}

pub fn run() -> Result<(), Box<dyn Error>> {
    let mut port = open_virtual_port(PORT_NAME)?;

    let (stop_tx, stop_rx) = mpsc::channel();
    ctrlc::set_handler(move || {
        let _ = stop_tx.send(());
    })?;

    let step = quarter_note(BPM);
    let name = note_name(NOTE);

    println!("Created virtual MIDI port: \"{CLIENT_NAME}:{PORT_NAME}\"");
    println!(
        "Playing {name} (note {NOTE}) on channel {} at {BPM} BPM: 1/4 note, then 1/4 rest ({} ms each).",
        CHANNEL + 1,
        step.as_millis()
    );
    println!("Connect the port to a synth (e.g. Juzi standalone). Press Ctrl+C to stop.\n");

    let start = Instant::now();
    let mut next_event = start;
    let mut bar: u64 = 1;

    // Each pass plays one half-bar: note on for a quarter, then a quarter of silence.
    // Deadlines are absolute so timing does not drift with print or send latency.
    loop {
        port.send(&[NOTE_ON | CHANNEL, NOTE, VELOCITY])?;
        println!(
            "[{:>8.3}s] #{bar:<5} NOTE ON  {name:<3} (note {NOTE}, velocity {VELOCITY})",
            start.elapsed().as_secs_f64()
        );

        next_event += step;
        if wait_until(next_event, &stop_rx) {
            port.send(&[NOTE_OFF | CHANNEL, NOTE, 0])?;
            break;
        }

        port.send(&[NOTE_OFF | CHANNEL, NOTE, 0])?;
        println!(
            "[{:>8.3}s] #{bar:<5} NOTE OFF {name:<3} -- rest",
            start.elapsed().as_secs_f64()
        );

        next_event += step;
        if wait_until(next_event, &stop_rx) {
            break;
        }
        bar += 1;
    }

    println!("\nStopped. All notes off.");
    port.close();
    Ok(())
}

/// Sleeps until `deadline`, returning `true` early if a stop was requested.
pub fn wait_until(deadline: Instant, stop: &mpsc::Receiver<()>) -> bool {
    let remaining = deadline.saturating_duration_since(Instant::now());
    !matches!(
        stop.recv_timeout(remaining),
        Err(mpsc::RecvTimeoutError::Timeout)
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn quarter_note_at_90_bpm_is_two_thirds_of_a_second() {
        let ms = quarter_note(90.0).as_secs_f64() * 1000.0;
        assert!((ms - 666.667).abs() < 0.001);
    }

    #[test]
    fn note_names_use_middle_c_as_c4() {
        assert_eq!(note_name(48), "C3");
        assert_eq!(note_name(60), "C4");
        assert_eq!(note_name(0), "C-1");
        assert_eq!(note_name(61), "C#4");
        assert_eq!(note_name(127), "G9");
    }
}
