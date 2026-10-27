# play_midi

Command line MIDI player for exercising the Juzi synth.

## Requirements

- Rust (stable) with Cargo
- Linux: ALSA sequencer (`/dev/snd/seq`) and headers (`sudo apt install libasound2-dev`)
- macOS: CoreMIDI (built in)

Windows has no native virtual MIDI ports and is not supported yet.

## Usage

```bash
cd Tools/play_midi
cargo run -- examples/twinkle.notes          # play a file once
cargo run -- --loop -n "tempo=90 (C3 r)x2"    # play inline notes, looped
cargo run -- examples/twinkle.notes --dry-run # print events, no MIDI port
cargo run -- --poc
```

### Playing notes

Notes are written in a small text notation, described in [NOTATION.md](NOTATION.md):

```text
tempo=100 C4/4 C G G | A A G/2 | [C4 E G]/2. r/4
```

Pass a file (or `-` for stdin), or inline text with `-n/--notes`. The player creates
a virtual MIDI port named `play_midi:play_midi`, sends each note on channel 1 and
prints events as they are sent. `-l/--loop` repeats until Ctrl+C; `--dry-run` parses
and prints the timed events without opening a port. Sounding notes are released on
exit.

### `--poc`

Creates a virtual MIDI output port, prints its name, and loops C3 (MIDI note 48;
middle C = C4 = 60, as on the Juzi keyboard) on channel 1 at 90 BPM: a quarter note
followed by a quarter rest. Each event is printed as it is sent. Press Ctrl+C to
stop; the sounding note is released before exiting.

Connect the port to a synth, for example the Juzi standalone app's MIDI input, or on
Linux with `aconnect -l` / `aconnect "play_midi:0" <synth-port>`.
