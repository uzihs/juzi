# Juzi Test Plan

This plan lists every automated regression test Juzi needs so that each pull request can be checked
before it is merged. The aim is to catch regressions in the user interface, the parameters and presets,
and the sound engine (correctness, quality and artifacts). It also prepares for running the suite in CI
(see also [`.github/JUCE_Synth_CI_Testing_Plan.md`](../.github/JUCE_Synth_CI_Testing_Plan.md)).

Status legend: ✅ implemented · ⏳ planned (not written yet)

## How to run

```bash
cmake --preset default                       # configure (JUCE + GoogleTest via CPM)
cmake --build build --target JuziTest        # build only the tests
build/test/JuziTest                          # run everything
build/test/JuziTest --gtest_filter='Preset*' # run one area
ctest --preset default                       # same, through CTest (one process per test)
scripts/coverage.sh                          # measure code coverage; report in build/coverage/html/index.html
(cd Tools/play_midi && cargo test --locked)  # play_midi tool tests (no MIDI hardware needed)
```

- Building only `JuziTest` doesn't bump `cmake/BuildNumber.txt`. A full build runs the build-number target, which does.
- Tests use fixed seeds and temporary preset folders. Render-regression renders several seconds of audio for each factory preset, so suite runtime depends on the build and machine.
- Tests never touch the developer's real presets. Each processor under test points its preset folder at a temporary directory through `PresetManager::setPresetsDirectory`.
- UI tests (planned) run headless. Tests that need real desktop windows (pop-up menus) will skip when no display is present. To force them on Linux CI, set `JUZI_TEST_REQUIRE_DISPLAY=1` and run under `xvfb-run`.
- Acceptance tests for open bugs will be written as `DISABLED_` tests, so they don't block merges. Run them with `--gtest_also_run_disabled_tests`. When a bug is fixed, enable its test.
- `scripts/coverage.sh` builds a separate instrumented `JuziTest` in `build/coverage` and reports which code under `juzi/` the suite executes (Clang source-based coverage; see the README for what the numbers include). The `coverage` CI job publishes the same report as an artifact.

## Test infrastructure (`test/source`)

| File | Purpose | Status |
|---|---|---|
| `main.cpp` | GoogleTest entry point that sets up the JUCE GUI/message manager for the whole run. | ✅ |
| `helpers/SynthHarness.*` | Wraps `PluginProcessor` the way a host does: prepare, set parameters (plain values), load factory presets, render offline with sample-accurate MIDI and any block-size pattern. Uses a private temporary preset folder. | ✅ |
| `helpers/AudioAnalysis.*` | Signal measurements: finite/denormal/silence checks, peak, RMS, DC, step and second difference (click detector), envelopes, zero-crossing pitch, windowed spectrum (tone level, harmonics, THD, inharmonic power, band power, centroid). | ✅ |
| `helpers/AllocationCounter.*` | Counts heap allocations per thread (operator new and, on glibc, the malloc family) to prove the audio callback is real-time safe. Disabled in sanitizer builds. | ✅ |
| `helpers/UiDriver.*` | Headless UI driver: find components, click, double-click, drag and press with simulated mouse events (checks the target is really reachable), move sliders like a user, take snapshots and count pixels. | ✅ |

## Test catalogue

### 1. DSP building blocks

**`Oscillator` ✅ (`OscillatorTest.cpp`)**
- Sine, saw, square and triangle follow their formulas sample by sample.
- Output stays in [-1, 1] for every shape and many frequencies.
- Waveforms are periodic at the requested frequency (checked at 44.1, 48, 88.2, 96 and 192 kHz).
- `reset()` restarts the phase; changing the shape keeps the phase continuous.
- Only the expected DC offset for each shape.
- Phase accuracy over a 2-minute render (no drift).

**`Lfo` ✅ (`LfoTest.cpp`)**
- Silent until a depth is set; zero depth gives zero output.
- Output is unipolar in [0, depth].
- The period matches the rate.
- The sine starts at mid level; the square alternates between exactly 0 and depth.
- `reset()` restarts the cycle.
- Holds over the whole parameter range.

**`SynthVoice` ✅ (`SynthVoiceTest.cpp`)**
- `canPlaySound`; silence without a note.
- Exact MIDI pitch.
- Linear velocity.
- Adds into the buffer instead of overwriting it; renders only the requested region.
- Identical channels.
- The voice becomes free after the release; a hard stop is immediate.
- VCA amount blends between dry and enveloped; a negative amount can't boost.
- OSC 2 and noise are mixed in.
- ADSR changes take effect from the next note (no clicks mid-note).

### 2. Parameters, state and presets

**`Parameters` ✅ (`ParametersTest.cpp`)**
- A golden table of all 30 parameters: ID, order, name, range, step, skew, default, choices. This guards host automation and saved sessions against accidental changes.
- Version hint 2 everywhere.
- Unique IDs and names.
- The `Parameters` struct binds every parameter.
- ADSR snapshot.
- Step snapping.
- Value↔text round trip; modulation amounts display as "0.00"; choice names.

**`PresetManager` ✅ (`PresetManagerTest.cpp`)**
- Starts on Init; factory presets listed first with Init on top.
- Save:
  - creates a file, selects it and restores every parameter;
  - trims names and rejects empty names;
  - keeps illegal names inside the presets folder;
  - overwrites an existing preset;
  - keeps a user "Init" separate from the factory one;
  - sorts case-insensitively.
- Other file types are ignored.
- Corrupt or wrong-root files are listed but fail to load without changing anything; so does a file deleted after scanning.
- Out-of-range indices are rejected.
- Next/previous stop at the ends; next with no selection loads the first preset.
- Clearing the selection keeps values.
- The selection follows the preset across rescans; a deleted preset clears it.
- Change notifications are sent.
- The file format is stable; hand-written files load.
- Default folder location.

**`FactoryPresets` ✅**
- Every embedded preset defines every parameter, in range.
- For each preset (parameterised test): a single held note is finite, audible, never clips (peak ≤ 0 dBFS), has negligible DC and identical channels, and is silent after its release time.
- Chords stay finite.
- A state round trip reproduces the preset.

**`ProcessorState` ✅**
- `get`/`setStateInformation` round trip restores every parameter.
- The XML root is `Parameters`.
- Recalling a state clears the preset selection.
- Garbage, empty or wrong-root data is ignored.
- The standalone wrapper ignores state recall (by design).

### 3. Processor behaviour

**`PluginProcessorTest` / `VisualisationBuffer` ✅ (`PluginProcessorTest.cpp`, `VisualisationBufferTest.cpp`)**
- Display samples are available without an editor and match output audio and LFO oscillators.
- LFO samples remain continuous between 30 Hz display updates at 192 kHz.
- Display scratch storage stays fixed for short and oversized blocks.
- Sample queues preserve order across partial reads and wraparound, safely handle empty transfers, and drop new samples when full.

**`ProcessorLifecycle` ✅**
- Capabilities: name, MIDI in, no MIDI out, stereo output, tail, programs.
- Clean output across 44.1/48/96 kHz × block sizes 16/64/441/512/2048.
- Zero-length, mono and oversized blocks.
- Output does not depend on the block size (also with irregular block sizes).
- Re-prepare and sample-rate changes keep the pitch correct.
- Garbage in the output buffer is cleared.
- Instances are independent.

**`MidiHandling` ✅**
- Note-on and note-off are sample-accurate.
- Velocity 0 acts as note-off.
- Omni note-on; channel-specific note-off.
- Sustain pedal; CC120/CC123.
- 8-voice polyphony mixes linearly; the 9th note steals the quietest unprotected voice without a click.
- On-screen keyboard notes are injected.
- Non-note messages are harmless.
- Many events in one block; extreme notes (0, 127).

**`RealtimeSafety` ✅**
- No heap allocation in `processBlock` after warm-up: with notes, CCs and parameter changes, with the editor attached, and with varying block sizes ≤ the prepared size.
- Performance smoke test: 8 voices of a heavy preset render well faster than real time.

### 4. Sound quality, correctness and artifacts

**`SoundQuality` ✅**
- Pitch within ±1 cent across notes and sample rates.
- Harmonic signature of each waveform: sine purity (THD), saw 1/n, square odd harmonics 1/n, triangle 1/n².
- DC level.
- Linearity of velocity, volume and mixer levels.
- Noise is spectrally flat.
- Results are independent of the sample rate.
- 30 s stability.
- Two notes sum linearly without intermodulation.
- Identical channels.

**`Envelope` ✅**
- Attack, decay, sustain and release times and levels across the range.
- Parameter changes mid-note.
- ADSR 2 routing; two envelopes on the VCA multiply.
- A note-off during the attack is continuous.
- Release time does not depend on the sample rate.

**`Filter` ✅**
- Off is flat.
- Low-, high- and band-pass attenuation where expected.
- The spectral centroid rises monotonically with the cutoff.
- Stable at extreme cutoffs and under fast modulation.
- Notes don't depend on previous notes.

**`Modulation` ✅ (`ModulationTest.cpp`)**
- LFO→VCA rate, depth and amount (gain stays within the expected bounds); square LFO.
- Negative VCA amounts never boost.
- ADSR 2→Filter sweep; negative filter amounts darken; LFO→Filter at the LFO rate.
- Zero amounts have no effect.
- Clamped sums stay finite.
- The LFO restarts on each note.

**`Artifact` ✅ (`ArtifactTest.cpp`)**
- Click-free note onset, release, very short notes, legato and same-note retrigger, using a second-difference detector against the steady state.
- Exact silence after the release.
- No denormals during long releases.
- Seeded MIDI/parameter fuzzing stays finite and bounded; after all-notes-off it decays to silence.

**`RenderRegression` ✅ (`RenderRegressionTest.cpp`)**
- A statistical fingerprint per factory preset compared against `test/reference/render_fingerprints.json`: peak, RMS, envelope segments, octave-band levels, spectral centroid, release time. Tolerances are set from the measured run-to-run spread, because noise is unseeded.
- `JUZI_UPDATE_REFERENCES=1` rewrites the reference file; `JUZI_RENDER_DIR=<dir>` exports WAV files for listening.

### 5. User interface

**`Editor` ✅ (`EditorTest.cpp`)**
- Size 900×760.
- Opening and closing the editor 20 times while audio processing continues is safe.
- Display sample queues belong to the processor; the editor polls them on the message thread.
- Background colour.
- All controls lie inside the window, can be reached with the mouse and don't overlap.
- Minimum control sizes.
- Version label; section labels.
- Expected numbers of sliders, buttons, combos and keyboard; keyboard range.
- Look-and-feel.

**`EditorBinding` ✅ (`EditorBindingTest.cpp`)**
- Every control ↔ parameter in both directions.
- Labels sit above their controls.
- ADSR/LFO section order.
- Modulation-matrix rows and columns align with their headers.
- Text-box formats.

**`EditorInteraction` ✅ (`EditorInteractionTest.cpp`)**
- Dragging knobs and clicking linear sliders changes the parameters.
- Double-click resets to the default.
- Radio buttons select the shape and filter type.
- Manual helper push buttons and the rate knob are anchored to the bottom of the MOD MATRIX panel.
  The buttons turn orange while On and toggle looping MIDI playback.
- Switching helpers releases the previous phrase immediately; only one can be On, and both can be Off.
- A shared Helper Rate knob controls both phrases at 0.5-10 steps/second, defaulting to one step every 350 ms.
  Changes take effect when scheduling the next interval without restarting the phrase; double-click restores
  the default. This editor-only test control is not host-automatable or stored in presets.
- Mod-slider text.

**`EditorPresetBar` ✅ (`EditorPresetBarTest.cpp`)**
- Combo items, separator and IDs.
- Selecting an item loads the preset.
- Previous/next enable states and clicks.
- The bar refreshes after a save or a state recall.

**`DisplayComponents` ✅ (`DisplayComponentsTest.cpp`)**
- The ADSR display draws its sustain plateau at the right height.
- The oscilloscope draws a trace only when it has enough samples.
- Oscilloscope end to end.
- The editor timer drains both oscilloscope and LFO sample queues.

### 6. Known issues (`KnownIssues` ✅ (`KnownIssuesTest.cpp`), open ones are `DISABLED_`)

Polyphonic output is limited to full scale by a linked master limiter. Single notes below the
ceiling retain their original level, and voices continue to sum linearly when limiting is inactive.

The remaining disabled acceptance tests describe open bugs and are expected to fail today.

| Test | Issue |
|---|---|
| Retriggering the same note doesn't build up | #17 |
| No stuck on-screen-keyboard note after re-prepare | #63 |
| Pitch bend and mod wheel respond | #64 |
| No audible aliasing on high saw notes | #7 |
| Default parameter state has an envelope (no click) | default state vs Init |
| Presets with missing parameters reset them to defaults | — |
| Filter stays stable at low sample rates | to confirm |

Fixed bugs keep their test here, enabled, as a regression guard:

| Test | Issue |
|---|---|
| Volume and mixer changes are smoothed (no zipper noise) | #14 |
| Filter cutoff changes are smoothed | #14 |
| Modulation amount changes are smoothed | #14 |

### 7. MIDI playback with `play_midi` (`Tools/play_midi`)

`play_midi` creates a virtual MIDI output port and plays a fixed pattern (`--poc`) or, once #126 lands,
ABC notation tunes (`FILE.abc`, `--notes`, `--loop`, `--dry-run`). That lets tests drive Juzi with
realistic, human-readable phrases instead of hand-built `MidiBuffer`s. The tests below are in two tiers:

- **Offline tier (deterministic, blocking in CI):** `play_midi` turns ABC tunes into MIDI files.
  `JuziTest` renders them through `SynthHarness` and measures the audio. No MIDI ports, audio devices
  or wall-clock timing are used, so these tests follow the maintenance rules below.
- **Live tier (end to end, real time):** `play_midi` sends to the Juzi standalone app through a real
  virtual port, and the audio is captured from a loopback device. This tier uses wall-clock time and
  OS devices, so it runs as a separate, non-blocking job (or locally) and never gates merges.

**`play_midi` tool tests ✅ (`Tools/play_midi`, CI job "play_midi tool (Rust)")**
- `--poc`: C3 note messages on channel 1; quarter note at 90 BPM; note/rest alternation and log lines;
  each event waits a full step; schedule re-anchors instead of bursting when it falls behind.
- The note is released on stop, on a MIDI send failure and on a stdout write failure.
- CLI parsing; the built binary's `--help`, `--version`, no-argument and unknown-option behaviour.
- ABC parser and scheduler (pitch, accidentals, keys, lengths, tempo, chords, ties, tuplets, repeats,
  dynamics, error positions) and `--dry-run` output: ✅ in #126, not merged yet.

**Prerequisites for the tiers below ⏳**
- `play_midi --export FILE.mid`: write the scheduled events of a tune as a Standard MIDI File, with the
  same ordering as live playback (note offs before note ons at the same tick).
- Shared tune fixtures in `test/midi/` (ABC sources plus the generated `.mid` files). A Rust test
  regenerates the `.mid` files and fails if they differ from the committed ones, so the C++ suite never
  needs cargo and the two tools can't drift apart silently.
- `SynthHarness::renderMidiFile` loads a `.mid` file with `juce::MidiFile` and renders it sample-accurately
  at any sample rate and block-size pattern.
- Live tier only: a way to pre-select the MIDI input in the standalone app (a seeded standalone settings
  file, or a command-line option), and a Linux runner with the ALSA sequencer and a loopback sound card
  (`snd-seq`, `snd-aloop`; to confirm on GitHub-hosted runners).

**`MidiFilePlayback` ⏳ (offline tier, `MidiFilePlaybackTest.cpp`)**
- Pitch tracking: every note of a monophonic tune (scale over the full keyboard range, accidentals, key
  signatures) is within ±1 cent of the pitch its ABC note names, with C = middle C = MIDI 60.
- Timing: each note onset and release lands on the sample the MIDI file schedules, for several tempos,
  sample rates and irregular block sizes.
- Rhythm features render as written: a rest adds no onset, and the output is silent from the end of the
  previous note's release tail to the end of the rest (a rest shorter than the release may have no silent
  part); ties give one onset; repeated pitches retrigger with a separate onset and no click; broken rhythm
  and tuplets keep the bar length.
- Repeats and endings: the rendered note count and order match the expanded tune.
- Dynamics: `!p!`..`!fff!` produce increasing levels that follow the linear velocity response.
- Chords: with the limiter inactive, a chord of up to 8 notes matches the sum of its single-note renders
  scaled by the polyphony headroom (1/N for N held notes, as in
  `MidiHandling.EightVoicesMixLinearlyBelowTheLimiterCeiling`); a 9-note chord steals a voice without a
  click (same detector as `Artifact`).
- Every factory preset plays the reference tunes finite, unclipped (peak ≤ 0 dBFS), with negligible DC
  and identical channels, and is silent after the final release.
- Realtime safety: no heap allocation in `processBlock` while a whole tune plays.

**`TuneRenderRegression` ⏳ (offline tier)**
- A fingerprint per reference tune × selected presets (onset count, per-note pitch, RMS envelope,
  octave-band levels), stored next to the existing render fingerprints and updated with
  `JUZI_UPDATE_REFERENCES=1`. `JUZI_RENDER_DIR=<dir>` exports WAV files for listening.

**`LiveMidi` ⏳ (live tier, script `scripts/live-midi-test.sh`, non-blocking)**
- Port discovery: with `play_midi --poc` running, the standalone app lists and opens
  `play_midi:play_midi POC` as a MIDI input.
- `--poc` smoke test with the Init preset (300 ms release): every ≈666.7 ms a C3 (≈130.8 Hz) note starts
  and sounds for ≈666.7 ms; during each ≈666.7 ms MIDI rest the release tail decays, leaving a silent
  interval of about 366 ms before the next note. The app stays responsive.
- Clean stop: stopping `play_midi` with Ctrl+C mid-note leaves no stuck note; the capture decays to
  silence within the preset's release time.
- Abrupt stop: killing `play_midi` with SIGKILL mid-note. No note-off is sent, so the note is expected to
  keep sounding; neither changing preset nor pressing another key releases it. Record the observed
  behaviour when the port disappears, track any fix as a known issue, and reset the test by sending the
  matching note-off (or restarting the app).
- Port churn: starting and stopping `play_midi` repeatedly while the app runs neither crashes nor leaves
  notes sounding.
- Timing jitter: onset intervals of a looped tune stay within ±5 ms of the schedule (report only; not an
  assertion that gates CI).
- Soak: `play_midi --loop` for 10 minutes with the app running shows no crash, xrun warnings or memory
  growth.
- Manual listening checklist: play each tune in `Tools/play_midi/examples` with the factory presets
  before a release.

## CI recommendations

- Linux job: install the JUCE dependencies, build `JuziTest`, run `xvfb-run -a env JUZI_TEST_REQUIRE_DISPLAY=1 build/test/JuziTest --gtest_output=xml:test-results.xml`, and publish the XML report.
- Build both Debug (JUCE assertions on) and Release (optimised DSP).
- Add an ASan/UBSan build. Allocation counting switches itself off there. A TSan build is tracked in #26.
- Validate the VST3 with pluginval as a separate step.
- Run the `play_midi` tests (`cargo fmt --check`, `cargo clippy`, `cargo test`) on every PR; this job exists.
- Run the offline `play_midi` tier inside `JuziTest`, so it blocks merges like every other suite.
- Run the live `play_midi` tier in a separate, non-blocking job (or nightly) on a runner with `snd-seq`
  and `snd-aloop`, and publish the captured WAV files and the timing report as artifacts.
- Merge only when every blocking test passes.

## Maintenance rules

- Every bug fix comes with a test that fails before the fix. Enable the matching `DISABLED_` known-issue test.
- Every new parameter, preset or control extends the golden tables and UI checks in the same PR.
- Keep tests deterministic: no wall-clock timing in assertions, a fixed random seed, temporary directories only.
- Prefer measuring behaviour (pitch, level, spectrum, timing) over comparing raw samples, so harmless refactors don't break tests.
