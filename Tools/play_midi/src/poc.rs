//! Proof of concept: a virtual MIDI output port that loops a single note.

use std::error::Error;
use std::io::{self, Write};
use std::sync::mpsc;
use std::time::{Duration, Instant};

pub const CLIENT_NAME: &str = "play_midi";
pub const POC_PORT_NAME: &str = "play_midi POC";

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

fn note_on() -> [u8; 3] {
    [NOTE_ON | CHANNEL, NOTE, VELOCITY]
}

fn note_off() -> [u8; 3] {
    [NOTE_OFF | CHANNEL, NOTE, 0]
}

/// Prints `ready`, then blocks until a line (or the end of input) arrives on stdin, so
/// a caller can connect to the port before anything is played. Returns `true` if a
/// stop was requested first.
pub fn wait_for_start(stop: &mpsc::Receiver<()>) -> Result<bool, Box<dyn Error>> {
    println!("ready");
    io::stdout().flush()?;

    let (go_tx, go_rx) = mpsc::channel();
    std::thread::spawn(move || {
        let _ = io::stdin().read_line(&mut String::new());
        let _ = go_tx.send(());
    });

    loop {
        match go_rx.recv_timeout(Duration::from_millis(20)) {
            Err(mpsc::RecvTimeoutError::Timeout) => {}
            _ => return Ok(false),
        }
        if stop.try_recv().is_ok() {
            return Ok(true);
        }
    }
}

pub fn run(port_name: &str, wait: bool) -> Result<(), Box<dyn Error>> {
    let mut port = open_virtual_port(port_name)?;

    let (stop_tx, stop_rx) = mpsc::channel();
    ctrlc::set_handler(move || {
        let _ = stop_tx.send(());
    })?;

    let step = quarter_note(BPM);

    println!("Created virtual MIDI port: \"{CLIENT_NAME}:{port_name}\"");
    if wait && wait_for_start(&stop_rx)? {
        port.close();
        return Ok(());
    }
    println!(
        "Playing {} (note {NOTE}) on channel {} at {BPM} BPM: 1/4 note, then 1/4 rest ({} ms each).",
        note_name(NOTE),
        CHANNEL + 1,
        step.as_millis()
    );
    println!("Connect the port to a synth (e.g. Juzi standalone). Press Ctrl+C to stop.\n");

    let result = play(
        |message: &[u8]| Ok(port.send(message)?),
        &mut io::stdout().lock(),
        &stop_rx,
        step,
    );
    port.close();
    result?;

    println!("\nStopped. All notes off.");
    Ok(())
}

/// Plays until a stop is requested, then releases the note on every exit path,
/// including a failed send or stdout write.
fn play(
    mut send: impl FnMut(&[u8]) -> Result<(), Box<dyn Error>>,
    out: &mut impl Write,
    stop: &mpsc::Receiver<()>,
    step: Duration,
) -> Result<(), Box<dyn Error>> {
    let result = play_loop(&mut send, out, stop, step);
    let released = send(&note_off());
    result.and(released)
}

/// Loops note on / rest until a stop is requested, logging each event as it is sent.
fn play_loop(
    send: &mut impl FnMut(&[u8]) -> Result<(), Box<dyn Error>>,
    out: &mut impl Write,
    stop: &mpsc::Receiver<()>,
    step: Duration,
) -> Result<(), Box<dyn Error>> {
    let name = note_name(NOTE);
    let start = Instant::now();
    let mut next_event = start;
    let mut bar: u64 = 1;

    // Each pass plays one half-bar: note on for a quarter, then a quarter of silence.
    // Deadlines are absolute so timing does not drift with print or send latency.
    loop {
        send(&note_on())?;
        writeln!(
            out,
            "[{:>8.3}s] #{bar:<5} NOTE ON  {name:<3} (note {NOTE}, velocity {VELOCITY})",
            start.elapsed().as_secs_f64()
        )?;

        next_event = next_deadline(next_event, step, Instant::now());
        if wait_until(next_event, stop) {
            return Ok(());
        }

        send(&note_off())?;
        writeln!(
            out,
            "[{:>8.3}s] #{bar:<5} NOTE OFF {name:<3} -- rest",
            start.elapsed().as_secs_f64()
        )?;

        next_event = next_deadline(next_event, step, Instant::now());
        if wait_until(next_event, stop) {
            return Ok(());
        }
        bar += 1;
    }
}

/// Advances the schedule by one step, re-anchoring to `now` if playback fell more than
/// a step behind (e.g. the process was suspended) so overdue events are not burst out.
fn next_deadline(previous: Instant, step: Duration, now: Instant) -> Instant {
    (previous + step).max(now)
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

    type PlayResult = Result<(), Box<dyn Error>>;

    #[test]
    fn quarter_note_at_90_bpm_is_two_thirds_of_a_second() {
        let ms = quarter_note(90.0).as_secs_f64() * 1000.0;
        assert!((ms - 666.667).abs() < 0.001);
    }

    #[test]
    fn next_deadline_keeps_absolute_schedule_when_on_time() {
        let t0 = Instant::now();
        let step = Duration::from_millis(500);
        assert_eq!(
            next_deadline(t0, step, t0 + Duration::from_millis(10)),
            t0 + step
        );
    }

    #[test]
    fn next_deadline_reanchors_when_more_than_a_step_behind() {
        let t0 = Instant::now();
        let step = Duration::from_millis(500);
        let now = t0 + Duration::from_secs(5);
        assert_eq!(next_deadline(t0, step, now), now);
    }

    #[test]
    fn note_names_use_middle_c_as_c4() {
        assert_eq!(note_name(48), "C3");
        assert_eq!(note_name(60), "C4");
        assert_eq!(note_name(0), "C-1");
        assert_eq!(note_name(61), "C#4");
        assert_eq!(note_name(127), "G9");
    }

    /// Plays with a recording sender that requests a stop after `stop_after` messages.
    fn play_recorded(
        stop_after: usize,
        step: Duration,
        out: &mut impl Write,
    ) -> (PlayResult, Vec<[u8; 3]>) {
        let (stop_tx, stop_rx) = mpsc::channel();
        let mut sent = Vec::new();
        let result = play(
            |message: &[u8]| {
                sent.push(message.try_into()?);
                if sent.len() == stop_after {
                    stop_tx.send(())?;
                }
                Ok(())
            },
            out,
            &stop_rx,
            step,
        );
        (result, sent)
    }

    struct FailingWriter;

    impl Write for FailingWriter {
        fn write(&mut self, _: &[u8]) -> io::Result<usize> {
            Err(io::Error::from(io::ErrorKind::BrokenPipe))
        }

        fn flush(&mut self) -> io::Result<()> {
            Ok(())
        }
    }

    #[test]
    fn note_messages_are_c3_on_channel_1() {
        assert_eq!(note_on(), [0x90, 48, 100]);
        assert_eq!(note_off(), [0x80, 48, 0]);
    }

    #[test]
    fn stop_before_first_rest_still_releases_the_note() {
        let (stop_tx, stop_rx) = mpsc::channel();
        stop_tx.send(()).unwrap();
        let mut sent = Vec::new();
        let mut out = Vec::new();

        play(
            |message: &[u8]| {
                sent.push(message.to_vec());
                Ok(())
            },
            &mut out,
            &stop_rx,
            Duration::from_secs(60),
        )
        .unwrap();

        assert_eq!(sent, [note_on().to_vec(), note_off().to_vec()]);
        let log = String::from_utf8(out).unwrap();
        assert_eq!(log.lines().count(), 1);
        assert!(log.contains("#1     NOTE ON  C3  (note 48, velocity 100)"));
    }

    #[test]
    fn alternates_note_and_rest_and_logs_each_event() {
        let mut out = Vec::new();
        let (result, sent) = play_recorded(4, Duration::from_millis(1), &mut out);

        result.unwrap();
        // Two half-bars, then the final release when the stop arrives.
        assert_eq!(
            sent,
            [note_on(), note_off(), note_on(), note_off(), note_off()]
        );
        let log = String::from_utf8(out).unwrap();
        let events: Vec<&str> = log
            .lines()
            .map(|line| line.split_once("] ").expect("timestamp prefix").1)
            .collect();
        assert_eq!(
            events,
            [
                "#1     NOTE ON  C3  (note 48, velocity 100)",
                "#1     NOTE OFF C3  -- rest",
                "#2     NOTE ON  C3  (note 48, velocity 100)",
                "#2     NOTE OFF C3  -- rest",
            ]
        );
    }

    #[test]
    fn each_event_waits_a_full_step() {
        let step = Duration::from_millis(20);
        let started = Instant::now();
        let (result, _) = play_recorded(4, step, &mut io::sink());

        result.unwrap();
        // The waits after the first three events run to their deadlines; the stop
        // sent with the fourth event cuts the last one short.
        assert!(started.elapsed() >= step * 3);
    }

    #[test]
    fn stdout_failure_after_note_on_still_releases_the_note() {
        let (stop_tx, stop_rx) = mpsc::channel::<()>();
        let mut sent = Vec::new();

        let result = play(
            |message: &[u8]| {
                sent.push(message.to_vec());
                Ok(())
            },
            &mut FailingWriter,
            &stop_rx,
            Duration::from_secs(60),
        );

        assert!(result.is_err());
        assert_eq!(sent, [note_on().to_vec(), note_off().to_vec()]);
        drop(stop_tx);
    }

    #[test]
    fn send_failure_is_reported_and_release_is_still_attempted() {
        let (_stop_tx, stop_rx) = mpsc::channel::<()>();
        let mut attempts = Vec::new();

        let result = play(
            |message: &[u8]| {
                attempts.push(message.to_vec());
                Err("port closed".into())
            },
            &mut io::sink(),
            &stop_rx,
            Duration::from_secs(60),
        );

        assert_eq!(result.unwrap_err().to_string(), "port closed");
        assert_eq!(attempts, [note_on().to_vec(), note_off().to_vec()]);
    }
}
