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

# live MIDI tests: build play_midi, then point the tests at it (macOS, or Linux with /dev/snd/seq)
(cd Tools/play_midi && cargo build)
JUZI_PLAY_MIDI=$PWD/Tools/play_midi/target/debug/play_midi build/test/JuziTest --gtest_filter='LiveMidi.*'
```

- Building only `JuziTest` doesn't bump `cmake/BuildNumber.txt`. A full build runs the build-number target, which does.
- Tests use fixed seeds and temporary preset folders. Render-regression renders several seconds of audio for each factory preset, so suite runtime depends on the build and machine.
- Tests never touch the developer's real presets. Each processor under test points its preset folder at a temporary directory through `PresetManager::setPresetsDirectory`.
- UI tests (planned) run headless. Tests that need real desktop windows (pop-up menus) will skip when no display is present. To force them on Linux CI, set `JUZI_TEST_REQUIRE_DISPLAY=1` and run under `xvfb-run`.
- `LiveMidi` tests need virtual MIDI ports (CoreMIDI on macOS, the ALSA sequencer `/dev/snd/seq` on Linux) and the `play_midi` binary in `JUZI_PLAY_MIDI`. Without them they skip; `JUZI_TEST_REQUIRE_MIDI=1` turns a skip into a failure, as in the `Live MIDI` CI job.
- Acceptance tests for open bugs will be written as `DISABLED_` tests, so they don't block merges. Run them with `--gtest_also_run_disabled_tests`. When a bug is fixed, enable its test.
- `scripts/coverage.sh` builds a separate instrumented `JuziTest` in `build/coverage` and reports which code under `juzi/` the suite executes (Clang source-based coverage; see the README for what the numbers include). The `coverage` CI job publishes the same report as an artifact.

## Test infrastructure (`test/source`)

| File | Purpose | Status |
|---|---|---|
| `main.cpp` | GoogleTest entry point that sets up the JUCE GUI/message manager for the whole run. | ✅ |
| `helpers/SynthHarness.*` | Wraps `PluginProcessor` the way a host does: prepare, set parameters (plain values), load factory presets, render offline with sample-accurate MIDI and any block-size pattern. Uses a private temporary preset folder. | ✅ |
| `helpers/AudioAnalysis.*` | Signal measurements: finite/denormal/silence checks, peak, RMS, DC, step and second difference (click detector), envelopes, zero-crossing pitch, windowed spectrum (tone level, harmonics, THD, inharmonic power, band power, centroid). | ✅ |
| `helpers/AllocationCounter.*` | Counts heap allocations per thread (operator new and, on glibc, the malloc family) to prove the audio callback is real-time safe. Disabled in sanitizer builds. | ✅ |
| `helpers/LiveMidiHost.*` | Hosts the processor the way the standalone app does: a `juce::MidiInput` feeds a `juce::AudioProcessorPlayer`, driven block by block at real-time pace by a stand-in audio device. Records every MIDI message with its arrival time and audio sample, the rendered audio, and the on-screen keyboard's held keys per block. | ✅ |
| `helpers/PlayMidiProcess.*` | Runs `Tools/play_midi` as a child process (POSIX): waits for its `ready` line, starts playback, sends Ctrl+C (SIGINT) or SIGKILL, and collects its output. | ✅ |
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
- Mod Wheel Lead opens its filter as the mod wheel goes up, without clipping.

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
- Pitch wheel bends held and new notes by ±2 semitones, per channel; centring restores the pitch.
- The mod wheel (CC1) is a mod matrix source for the VCA and the filter: per channel, applied to new notes, smoothed, and silent when unrouted.
- The on-screen wheels play on channel 1; the processor reports the latest wheel positions from any source.

**`LiveMidi` ✅ (`LiveMidiTest.cpp`, tunes in `test/midi/*.abc`)**

`play_midi --wait --port-name <unique>` plays an ABC tune into a virtual MIDI port that Juzi has opened through `LiveMidiHost`. Init preset with a 50 ms release.
- The port is found and opened.
- The tune arrives exactly: every note on and off in order, with play_midi's velocities (`!p!` = 60, `!f!` = 105), on channel 1, matching both `--dry-run` and what play_midi printed.
- Timing holds: each event's delivery delay stays within 30 ms of the first one's (measured against play_midi's printed send times, so a slow CI machine doesn't fail it), and the tune keeps its length.
- A held chord lights exactly its keys on the on-screen keyboard, and they go out after.
- Every note of the scale sounds at its pitch (±5 cents), with finite output below full scale.
- A repeated pitch alternates note off and on, and every strike sounds.
- After the tune the output is silent and no key is held.
- Ctrl+C releases the sounding note within 100 ms, and the output goes silent.
- `--loop` repeats the tune, one pass per second.
- Known issue (`DISABLED_`): a sender killed with SIGKILL leaves its note held.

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
- Pitch and mod wheels sit left of the keyboard; the pitch wheel springs back to the centre when released,
  the mod wheel stays where it is left, and both follow wheels moved on a MIDI controller.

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
| No audible aliasing on high saw notes | #7 |
| Default parameter state has an envelope (no click) | default state vs Init |
| Presets with missing parameters reset them to defaults | — |
| Filter stays stable at low sample rates | to confirm |
| A MIDI input that disappears without note offs releases its notes (`LiveMidi`) | — |

Fixed bugs keep their test here, enabled, as a regression guard:

| Test | Issue |
|---|---|
| Volume and mixer changes are smoothed (no zipper noise) | #14 |
| Filter cutoff changes are smoothed | #14 |
| Modulation amount changes are smoothed | #14 |
| Pitch bend and mod wheel respond | #64 |

## CI recommendations

- Linux job: install the JUCE dependencies, build `JuziTest`, run `xvfb-run -a env JUZI_TEST_REQUIRE_DISPLAY=1 build/test/JuziTest --gtest_output=xml:test-results.xml`, and publish the XML report.
- Build both Debug (JUCE assertions on) and Release (optimised DSP).
- Add an ASan/UBSan build. Allocation counting switches itself off there. A TSan build is tracked in #26.
- Validate the VST3 with pluginval as a separate step.
- Run the `LiveMidi` tests in their own job on macOS (`Live MIDI (play_midi to Juzi)`): GitHub's Linux runners have no ALSA sequencer and can't load one.
- Merge only when every test passes.

## Maintenance rules

- Every bug fix comes with a test that fails before the fix. Enable the matching `DISABLED_` known-issue test.
- Every new parameter, preset or control extends the golden tables and UI checks in the same PR.
- Keep tests deterministic: no wall-clock timing in assertions, a fixed random seed, temporary directories only. The `LiveMidi` tests are the exception: they test real-time delivery, so their timing checks compare against play_midi's own send times and leave room for a busy machine.
- Prefer measuring behaviour (pitch, level, spectrum, timing) over comparing raw samples, so harmless refactors don't break tests.
