# Implementation Plan: Remaining CI & Automated Testing Work for Juzi

## Context for the agent

The project already has a working CMake JUCE build, deterministic dependency pinning, and a GoogleTest harness with an initial passing test. This plan includes only remaining work that is not yet complete.

Implement tasks in order. Each task is self-contained with concrete deliverables and acceptance criteria.

**Guiding principles**
- Test the audio/model layer, not the GUI. GUI tests for plugins are brittle and low-value.
- Keep unit tests fast and deterministic (fixed seeds, fixed sample rates, no wall-clock timing).
- Treat `pluginval` as the single most important automated check.
- Everything must run headless on Linux, macOS, and Windows runners.

---

## Task 1 — Lifecycle & audio-safety tests

**Goal:** Catch crashes, NaNs, and uninitialized-state bugs in the processing lifecycle.

Write tests that:
1. **prepareToPlay / processBlock / releaseResources** cycle runs without crashing across a matrix of sample rates (44100, 48000, 96000) and block sizes (32, 64, 128, 512, 1024, and one odd size like 511).
2. **processBlock before prepareToPlay** does not crash (or is safely guarded).
3. **Empty buffer** (0 samples) and a **single-sample buffer** are handled.
4. **No NaN/Inf in output** for any of the above, given a basic note-on. Write a reusable helper `bool bufferIsFinite(const juce::AudioBuffer<float>&)`.
5. **No denormals leaking**: after a note-off and decay to silence, output is exactly silent or flushed, not denormal sludge. Assert magnitude below a small epsilon after the tail.
6. **Output bounds**: under a normal note at max velocity with default preset, samples stay within a sane range (for example, |x| <= 2.0) so accidental gain blowups are caught.

**Acceptance criteria**
- All lifecycle/safety tests pass locally.
- The finite-buffer and bounds helpers are reused by later tests.

---

## Task 2 — Parameter tests

**Goal:** Guarantee every parameter is well-behaved and serialization is correct.

Write tests that, iterating over **all** `processor.getParameters()`:
1. Each parameter's normalized value round-trips: set in `[0,1]`, read back, confirm consistency through the parameter's `convertTo0to1` / `convertFrom0to1` (or `AudioProcessorValueTreeState` equivalents).
2. Sweeping each parameter from 0 to 1 in steps and rendering a short block produces **finite, in-bounds** audio (no parameter value causes NaN/Inf or blowup).
3. **State round-trip:** call `getStateInformation`, mutate several parameters, call `setStateInformation` with the saved blob, and assert the original state is restored exactly for non-standalone wrapper types.
4. **Standalone policy check:** verify standalone intentionally does not restore persisted state at launch if that policy remains in place.
5. **Unknown/garbage state** passed to `setStateInformation` does not crash (feed random bytes and an empty block).

**Acceptance criteria**
- Parameter sweep + state tests pass.
- Tests are data-driven over the live parameter list, so newly added parameters are covered automatically.

---

## Task 3 — MIDI & voice logic tests

**Goal:** Verify the instrument responds correctly to MIDI and manages polyphony.

Write tests that:
1. **Note-on produces sound:** after a note-on, rendered RMS is above silence; after note-off and release tail, it returns toward silence.
2. **Velocity scales amplitude:** higher velocity produces greater RMS/peak than low velocity for the same pitch (assert monotonicity).
3. **Pitch:** a known MIDI note produces a fundamental near expected frequency (FFT peak within tolerance).
4. **Pitch bend** shifts detected fundamental in the correct direction.
5. **Sustain pedal (CC64):** note-off while sustain is held keeps voice sounding; releasing sustain ends it.
6. **Polyphony & voice stealing:** trigger beyond max voices, assert active voices never exceed limit and no crash/NaN occurs.
7. **All-notes-off / reset** silences everything.

**Acceptance criteria**
- MIDI behavior tests pass deterministically.
- FFT pitch helper is factored into a reusable utility.

---

## Task 4 — DSP correctness tests

**Goal:** Pin down core DSP building blocks independently of MIDI.

Write tests (adapted to exposed DSP units) that:
1. **Oscillator frequency accuracy** via FFT peak detection for each waveform.
2. **Filter behavior:** confirm cutoff attenuates the expected spectrum side and resonance increases gain near cutoff (assert relative dB changes).
3. **Envelope (ADSR):** assert expected attack/decay/sustain/release trends and timing windows at a known sample rate.
4. **Gain/level controls** scale output as expected.

**Acceptance criteria**
- DSP tests pass with platform-tolerant numeric tolerances.

---

## Task 5 — Render regression (snapshot) tests

**Goal:** Detect unintended sound changes over time.

**Steps**
1. Create a fixed deterministic scenario: known preset/state plus short MIDI sequence rendered offline at fixed sample rate and block size.
2. Store a compact reference fingerprint (RMS, peak, spectral centroid, selected FFT-band energies) rather than raw WAV.
3. Compare re-renders to the reference using tolerance-based checks, never bit-exact equality.
4. Document controlled snapshot regeneration for intentional DSP changes.

**Acceptance criteria**
- Unchanged code passes within tolerance.
- Deliberate DSP changes fail until references are regenerated.
- Reference fingerprints are committed and reviewable.

---

## Task 6 — Editor smoke test (the only GUI test)

**Goal:** Confirm editor open/close does not crash.

**Steps**
1. In a test or tiny harness, create processor, create editor via `createEditorIfNeeded()`, pump message loop briefly, then delete editor and processor.
2. On Linux CI, run this under `xvfb-run`.

**Acceptance criteria**
- Editor open/close runs without crash or leak under Xvfb on Linux.
- No pixel/layout assertions.

---

## Task 7 — GitHub Actions CI pipeline

**Goal:** Wire existing build and tests into a cross-platform pipeline.

**Steps**
1. Create `.github/workflows/ci.yml` triggered on push and pull_request.
2. Use matrix: `ubuntu-latest`, `macos-latest`, `windows-latest`.
3. Install required Linux JUCE deps (ALSA, X11, freetype, webkit/gtk, and related packages).
4. Cache CMake build outputs and CPM downloads keyed by lock inputs.
5. Run stages in order: configure + build, `ctest`, editor smoke test (Linux under Xvfb).
6. Upload test logs and build artifacts.
7. Add status badge to README.

**Acceptance criteria**
- Pull requests run green on all three platforms.
- Any failing build or test blocks merge.
- Logs/artifacts are downloadable from each run.

---

## Task 8 — Integrate pluginval (highest-priority CI gate)

**Goal:** Validate built plugins with host-like stress tests.

**Steps**
1. Download a pinned `pluginval` release in CI for each platform.
2. Run `pluginval` on built VST3 (and AU on macOS) at strictness 10 with fixed seed in headless mode.
3. Fail CI on any pluginval error; always upload pluginval logs as artifacts.
4. On macOS, run `auval` for the AU component.

**Acceptance criteria**
- pluginval gates the CI pipeline.
- pluginval logs are uploaded on pass and fail.

---

## Task 9 — Documentation

**Goal:** Make the test and CI system maintainable.

**Steps**
1. Add `TESTING.md` with local build/test/pluginval instructions, snapshot regeneration steps, and pinned tool versions.
2. Add a note in `CONTRIBUTING` or PR template that DSP changes requiring snapshot updates must include reviewed reference diffs.

**Acceptance criteria**
- A new contributor can run the full local verification flow from `TESTING.md` alone.

---

## Suggested commit / PR sequence

1. Lifecycle and audio-safety tests (Task 1)
2. Parameter and state tests (Task 2)
3. MIDI and voice tests (Task 3)
4. DSP correctness tests (Task 4)
5. Render regression tests (Task 5)
6. Editor smoke test (Task 6)
7. GitHub Actions pipeline (Task 7)
8. pluginval and auval integration (Task 8)
9. Documentation (Task 9)

## Out of scope (do not attempt)

- Automated GUI interaction tests (clicking knobs, simulating keyboard drags): brittle, low ROI.
- Pixel or screenshot comparison of the UI.
- Bit-exact audio comparisons across platforms: use tolerances instead.
