# Juzi - Project Instructions

Synth project built with the JUCE framework, managed with CMake.

## Pull Request Titles

- When a pull request relates to an issue, begin its title with `[Fixes issue #<number>]`, replacing `<number>` with the issue number.

## Framework and Build System

- **JUCE framework** (latest stable release). Reference JUCE documentation and API at https://juce.com/learn/documentation.
- **CMake** is the build system. Use JUCE's CMake integration (`juce_add_plugin`, `target_link_libraries` with `juce::` targets, etc.).
- Prefer `juce_add_plugin()` over `juce_add_gui_app()` for audio plugin targets.
- Keep `CMakeLists.txt` clean and modular; split into subdirectories if the project grows.

- **Creating new projects**
Use this template for new projects: https://github.com/JanWilczek/audio-plugin-template

## Building

```bash
cmake --preset default        # configure (downloads JUCE + GoogleTest via CPM)
cmake --build build --target Juzi_All JuziTest --parallel 2
```

After writing or changing code, run the platform-appropriate local CI script from the repository root:
- Linux (`uname -s` = `Linux`): `scripts/ci-linux.sh`
- macOS (`uname -s` = `Darwin`): `scripts/ci-macos.sh`

Run the script's `--help` for prerequisites. These scripts check formatting, distributable builds, CTest regressions, clang-tidy, ASan/UBSan, and Release VST3 pluginval validation. Fix failures caused by your changes and rerun before declaring completion. If the environment is unsupported or a check is blocked, report the exact limitation and checks not run; do not claim validation passed.
Also launch the standalone application when verifying interactive or audible behavior.
Plugin builds increment tracked `cmake/BuildNumber.txt`; do not commit incidental local increments.

### CI quality gates

- Use **clang-format 18** with the root `.clang-format` on project C++ in `juzi/` and `test/`. Linux check: `git ls-files -z -- 'juzi/*.h' 'juzi/*.cpp' 'test/*.h' 'test/*.cpp' | xargs -0 -r clang-format-18 --dry-run --Werror`. Never format JUCE, generated code, or legacy examples.
- Build `Juzi_All` and `JuziTest`; a test-only build cannot validate plugin wrappers. Keep Linux VST3/standalone and macOS universal x86_64/arm64 VST3/standalone/AU builds working.
- Configure with `-DJUZI_ENABLE_CLANG_TIDY=ON` and build `juzi_clang_tidy` to run clang-tidy 18 on the project module using `.clang-tidy`. Fix diagnostics without weakening the checks; dependency and generated translation units are excluded.
- Configure a separate sanitizer build with `cmake --preset default -B sanitizer-build -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 -DJUZI_ENABLE_SANITIZERS=ON`. Maintain bounds safety, defined arithmetic, RAII, and correct lifetimes; do not suppress project ASan/UBSan failures.
- Measure test coverage with `scripts/coverage.sh`: Clang source-based coverage in a separate `build/coverage` build (`-DJUZI_ENABLE_COVERAGE=ON`, builds only `JuziTest`). The CI `coverage` job runs it and uploads the HTML/lcov report; it must build and pass the tests, but there is no coverage threshold. Never combine `JUZI_ENABLE_COVERAGE` with `JUZI_ENABLE_SANITIZERS` (the allocation-counting tests skip under ASan and would under-report).
- Formatting, Linux/macOS distributable builds and tests, clang-tidy, and sanitizer runtime checks run on every CI push/PR. Analysis and sanitizer options are opt-in locally, but CI failures must be fixed.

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

- Use GoogleTest (integrated via CPM).
- Write simple, fast, deterministic tests that document behaviour.
- Focus on testing DSP logic, parameter mapping, and state management independently from the UI.
- Include characterization tests when working with legacy or third-party code.

## Build, Tooling, and Quality

- Enable strong compiler diagnostics (`-Wall -Wextra -Wpedantic` on GCC/Clang, `/W4` on MSVC).
- Use static analysis (clang-tidy) and sanitizers (ASan, UBSan) during development.
- Keep public headers lean; hide implementation details.
- Integrate CI for build validation when the project matures.

## Code Style

- Prioritise clarity, maintainability, and reliability.
- Keep solutions simple and focused; avoid over-engineering.
- Only add comments where the logic isn't self-evident.
- Follow JUCE naming conventions for JUCE-derived classes (PascalCase for types, camelCase for methods/variables).

## Software Engineering Guidance

Draw from these principles and authorities as relevant:

- **Modern C++ best practices** (Stroustrup, Sutter, Alexandrescu).
- **Clean code and SOLID principles** (Robert C. Martin).
- **Test-driven development** (Kent Beck).
- **Legacy code strategies** (Michael Feathers): establish seams, add characterization tests, refactor safely in small steps.
- **DevOps / CI best practices** (Jez Humble).
