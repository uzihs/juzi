# CLAUDE.md Template: JUCE Audio Plugins

When the user is building a JUCE audio plugin and accepts the offer of a CLAUDE.md file, use this template as the baseline. Adapt the bracketed sections based on the interview — but the structure, tech stack defaults, and "What NOT To Do" rules should remain consistent unless the user explicitly overrides them.

This template captures sensible defaults for JUCE plugin development based on widely accepted community conventions. Present these as the starting point and confirm briefly: "I'll use a standard JUCE setup — C++17, CMake, all plugin formats. Want to change anything for this project?"

**Always merge with `references/claude-md-principles-general.md`.** Include the universal "Coding Principles" section in the generated CLAUDE.md *before* the JUCE-specific sections below. The general principles cover architecture and design; this template covers C++/JUCE conventions and constraints.

---

## Template

```markdown
# [Project Name]

## What This Is
[One or two sentences — what the plugin does and who it's for.]

## Tech Stack
- **Framework:** JUCE
- **Language:** C++17
- **Build system:** CMake with CPM (CMake Package Manager) for dependency management
- **Plugin formats:** VST3, AU, AAX, Standalone
- [Add any project-specific additions here, e.g. specific JUCE modules, third-party libs approved during interview]

## Architecture Preferences
- Separate DSP processing from UI/editor code — PluginProcessor handles audio, PluginEditor handles drawing. They communicate through AudioProcessorValueTreeState (APVTS) parameters, not direct coupling.
- Each logical DSP component gets its own class (e.g., a filter, a delay line, an envelope follower). PluginProcessor owns and composes these — it shouldn't contain raw DSP math directly.
- Use APVTS for all user-facing parameters. Define parameters in a single function that returns the parameter layout.
- Keep the processor/editor split clean — the editor should be deletable without affecting audio processing.
- Always implement `getStateInformation()` and `setStateInformation()` to save and restore parameters. Plugins must recall their state correctly when a DAW session is reloaded.

## Code Style
- Follow JUCE coding conventions: camelCase for variables and methods, PascalCase for classes.
- Use the `juce::` namespace prefix explicitly (don't use `using namespace juce;`).
- Prefer RAII patterns — acquire resources in constructors, release in destructors.

## DSP Constraints
- No memory allocations in `processBlock()` — pre-allocate buffers in `prepareToPlay()`.
- No locks or blocking operations on the audio thread.
- Use `juce::SmoothedValue` for all audio-rate parameter changes to prevent zipper noise and discontinuities.
- Use `juce::dsp` module processors where they fit before writing custom DSP.

## What NOT To Do
- Don't add third-party dependencies without asking first.
- Don't use `juce::var` or dynamic typing where static types work.
- Don't put DSP logic in the editor/UI code.
- Don't use raw pointers — prefer `std::unique_ptr`, `std::shared_ptr`, or JUCE equivalents (`juce::ReferenceCountedObjectPtr`, etc.).
- Don't over-engineer — keep plugin architecture simple and flat. No deep inheritance hierarchies or unnecessary abstraction layers.
- Don't add features not specified in the PRD.
```

---

## Adaptation Notes

The template above is the default. During the interview, watch for these signals that indicate deviations:

- **User mentions a specific JUCE module** (e.g., `juce::dsp`, `juce_opengl`) → Add to Tech Stack.
- **User describes a multi-voice architecture** (synth, sampler) → Add a note under Architecture about voice management approach.
- **User mentions MIDI processing** → Add MIDI-specific constraints under DSP Constraints (e.g., "Process MIDI in processBlock alongside audio, don't defer to a separate handler").
- **User wants a custom UI framework** (e.g., OpenGL, custom look-and-feel) → Expand Architecture to note the UI approach.
- **User approves a third-party library** (e.g., fftw, Eigen) → Add it to Tech Stack and remove the blanket restriction from "What NOT To Do" for that specific library.

If none of these apply, use the template as-is with only the bracketed sections filled in.
