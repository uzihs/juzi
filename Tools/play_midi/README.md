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
cargo run -- examples/twinkle.abc                # play an ABC file once
cargo run -- --loop -n "[L:1/4] C E G c"        # play inline ABC, looped
cargo run -- tunes.abc --tune 3                  # play tune X:3 from a collection
cargo run -- examples/twinkle.abc --dry-run      # print events, no MIDI port
cargo run -- --poc
```

### Playing ABC

Tunes are written in standard [ABC notation](https://abcnotation.com/wiki/abc:standard:v2.1);
[ABC.md](ABC.md) lists the supported subset.

```abc
X:1
M:4/4
L:1/4
K:G
G A B c | d2 B2 |
```

Pass a file (or `-` for stdin), or inline ABC with `-n/--notes`. The player creates a
virtual MIDI port named `play_midi:play_midi`, sends each note on channel 1 and prints
events as they are sent. `-l/--loop` repeats until Ctrl+C; `--dry-run` parses and prints
the timed events without opening a port. Sounding notes are released on exit.

### Driving it from a test

`--port-name NAME` names the virtual port (default `play_midi`, or `play_midi POC` with
`--poc`), so parallel runs don't collide. With `--wait`, play_midi creates the port, prints
`ready` and waits for a line on stdin before it plays, so a listener can connect first and
miss nothing. Juzi's `LiveMidi` tests use both; see `docs/TEST_PLAN.md`. A custom name also
keeps the Juzi editor from connecting to the port automatically, since it only picks up `play_midi`.

```bash
echo | cargo run -- --wait --port-name juzi-test -n "C D E"
```

### `--poc`

Creates a virtual MIDI output port, prints its name, and loops C3 (MIDI note 48;
middle C = C4 = 60, as on the Juzi keyboard) on channel 1 at 90 BPM: a quarter note
followed by a quarter rest. Each event is printed as it is sent. Press Ctrl+C to
stop; the sounding note is released before exiting.

While its editor is open, Juzi's standalone app checks every second for the
`play_midi` MIDI input and enables it automatically if it is not already enabled.
You can start either app first;
Juzi will also reconnect after `play_midi` restarts. Other enabled MIDI inputs
are left unchanged. This applies only to the standalone app: AU/VST3 plugins
continue to receive MIDI through their host's routing.
Closing the editor stops connection retries but leaves already-enabled inputs
connected; reopening it resumes retries.

For other synths, connect the port manually, or on Linux use
`aconnect -l` / `aconnect "play_midi:0" <synth-port>`.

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

ABC files used by tests live in `tests/fixtures/`, independently of the editable
files in `examples/`. Keep fixture changes and their expected test output in sync.
