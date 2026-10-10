# Juzi - Copilot Instructions

Synth project built with the JUCE framework, managed with CMake.

## General workflow and guidelines
- When you finish making changes, do NOT run the tests. Instead, build the project and run the standalone application.
- When creating a pull request, create it open and ready for review; do not create draft pull requests.

## Framework and Build System

- **JUCE framework** (latest stable release). Reference JUCE documentation and API at https://juce.com/learn/documentation.
- **CMake** is the build system. Use JUCE's CMake integration (`juce_add_plugin`, `target_link_libraries` with `juce::` targets, etc.).
- Prefer `juce_add_plugin()` over `juce_add_gui_app()` for audio plugin targets.
- Keep `CMakeLists.txt` clean and modular; split into subdirectories if the project grows.

- Used  JUCE_DECLARE_NON_COPYABLE, JUCE_DECLARE_NON_MOVEABLE and/or JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR, as appropriate, to prevent unintended copying/moving of classes that manage resources or have non-trivial lifetimes.

- **Creating new projects** 
Use this template for new projects: https://github.com/JanWilczek/audio-plugin-template


## C++ Standards and Practices

- Target **C++20** minimum (or newer if JUCE and all target platforms support it).
- Follow the ISO C++ Standard, C++ Core Guidelines, and CERT C++ where applicable.
- Prefer RAII and value semantics; make ownership and lifetimes explicit; avoid manual memory management.
- Use `std::unique_ptr` and `juce::OwnedArray` / JUCE smart pointer types where appropriate.
- Apply a consistent error handling policy with clear contracts and safety guarantees.

## Architecture and Design

- Maintain clear separation between audio processing (DSP), parameter management, and UI.
- Apply Clean Architecture / DDD principles where useful: clear boundaries, composition over deep inheritance, well-defined interfaces.
- Favour JUCE idiomatic patterns (e.g., `AudioProcessor` / `AudioProcessorEditor` split, `AudioProcessorValueTreeState` for parameters).
- Keep the audio thread real-time safe: no allocations, no locks, no blocking calls in `processBlock`.
- Design for correctness first; measure before optimizing; optimize only with evidence.

## Concurrency

- Use JUCE threading utilities (`juce::Thread`, `juce::MessageManager`, `juce::AsyncUpdater`) and standard C++ facilities.
- Respect the strict separation between the audio thread and the message thread.
- Use lock-free data structures (e.g., `juce::Atomic`, `juce::AbstractFifo`) for audio-thread communication.

## Testing

- Use a mainstream C++ testing framework (Catch2, GoogleTest, or similar).
- Write simple, fast, deterministic tests that document behaviour.
- Focus on testing DSP logic, parameter mapping, and state management independently from the UI.
- Include characterization tests when working with legacy or third-party code.

## Build, Tooling, and Quality

- Enable strong compiler diagnostics (`-Wall -Wextra -Wpedantic` on GCC/Clang, `/W4` on MSVC).
- Use static analysis (clang-tidy) and sanitizers (ASan, UBSan) during development.
- Keep public headers lean; hide implementation details.
- Integrate CI for build validation when the project matures.
- Make sure that there are no warnings in the build

## Code Style

- Prioritise clarity, maintainability, and reliability.
- Keep solutions simple and focused; avoid over-engineering.
- Only add comments where the logic isn't self-evident.
- Don't use assignment in `if` expressions.
- Follow JUCE naming conventions for JUCE-derived classes (PascalCase for types, camelCase for methods/variables).

## Session Learnings (May 2026)

- **ADSR lifecycle rule (critical):** Do not call `juce::ADSR::setParameters()` continuously during active playback. Apply ADSR parameters at safe transition points (e.g. before `noteOn`) to avoid envelope discontinuities and clicks.
- For click/pop bugs, prefer a hypothesis-driven DSP workflow: isolate likely signal discontinuities first (voice lifecycle, envelope transitions, oscillator/filter resets), validate each change audibly, and keep only causal fixes.
- If a mitigation does not address the root cause (for example a temporary de-click smoothing layer), remove it to keep the signal path minimal and easier to reason about.
- When code readability improves without behavior change, prefer modern C++ cleanup patterns used in this repo (e.g., `std::ranges::sort`, `std::erase_if`, explicit local variables instead of assignment in `if` expressions).

## Software Engineering Guidance

Draw from these principles and authorities as relevant:

- **Modern C++ best practices** (Stroustrup, Sutter, Alexandrescu).
- **Clean code and SOLID principles** (Robert C. Martin).
- **Test-driven development** (Kent Beck).
- **Legacy code strategies** (Michael Feathers): establish seams, add characterization tests, refactor safely in small steps.
- **DevOps / CI best practices** (Jez Humble).
