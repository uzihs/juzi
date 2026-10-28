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
cargo run -- --poc
```

### `--poc`

Creates a virtual MIDI output port, prints its name, and loops C3 (MIDI note 48;
middle C = C4 = 60, as on the Juzi keyboard) on channel 1 at 90 BPM: a quarter note
followed by a quarter rest. Each event is printed as it is sent. Press Ctrl+C to
stop; the sounding note is released before exiting.

Connect the port to a synth, for example the Juzi standalone app's MIDI input, or on
Linux with `aconnect -l` / `aconnect "play_midi:0" <synth-port>`.

## Tests

```bash
cd Tools/play_midi
cargo test
```

Unit tests drive the playback loop with a recording MIDI sender, so they need no
MIDI hardware; integration tests in `tests/` run the built binary. CI runs
`cargo fmt --check`, `cargo clippy --all-targets -- -D warnings` and `cargo test`
on every pull request (the `play_midi tool (Rust)` job), and so do
`scripts/ci-linux.sh` and `scripts/ci-macos.sh`.
