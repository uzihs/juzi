# Juzi
Synth project, developed with Juce Framework (and the help of Gen AI)

## Building the project:
cmake --preset default          # configure (downloads JUCE + GoogleTest via CPM)
(for release build: cmake --preset release)
cmake --build --preset default  # compile


## Build and Run tests:
cmake --build build --target JuziTest   # doesn't bump cmake/BuildNumber.txt
build/test/JuziTest --gtest_filter='Preset*'


Build all, without tests: cmake --build build --target Juzi_All --parallel
Build only standalone: cmake --build build --target Juzi_Standalone --parallel

## CI quality checks

Every push and pull request runs clang-format 18, Linux and macOS builds of
`Juzi_All` plus `JuziTest`, project-only clang-tidy 18, and Linux ASan/UBSan runtime
checks. macOS builds universal x86_64/arm64 VST3, AU, and standalone targets; Linux
builds VST3 and standalone. Linux tests run under Xvfb so UI coverage is not skipped.

On a Mac, run the local CI-equivalent checks with `scripts/ci-macos.sh`.
Install Xcode Command Line Tools, CMake, and LLVM 18 tools first; see
`scripts/ci-macos.sh --help` for prerequisites and what it runs.

Format only tracked project C++ (not JUCE, build output, or legacy examples):

```bash
git ls-files -z -- 'juzi/*.h' 'juzi/*.cpp' 'test/*.h' 'test/*.cpp' \
  | xargs -0 -r clang-format-18 -i
# Replace -i with --dry-run --Werror to check without changing files.
```

The root `.clang-format` uses LLVM style with four-space indentation, Allman
braces, JUCE-style spaces before parentheses, and a 120-column limit. Use version
18 to match CI.

Static analysis and sanitizers are opt-in CMake options for local development,
but run as blocking CI jobs:

```bash
cmake --preset default -DJUZI_ENABLE_CLANG_TIDY=ON
cmake --build build --target juzi_clang_tidy --parallel 2

cmake --preset default -B sanitizer-build \
  -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 \
  -DJUZI_ENABLE_SANITIZERS=ON
cmake --build sanitizer-build --target Juzi_Standalone JuziTest --parallel 2
```

clang-tidy checks the `juzi/juzi.cpp` module amalgamation and project headers and
sources only; it does not analyse JUCE, plugin wrappers, or generated resources.
Sanitizers instrument the project and linked JUCE module code, not host-side
build tools. CI runs CTest with leak detection and fatal ASan/UBSan diagnostics.
The sanitizer job builds executable hosts (standalone and tests), avoiding loading
an ASan plugin into JUCE's unsanitized VST3 manifest helper. Regular platform jobs
still build every distributable format.
For local smoke checking, launch the standalone application after building.
Plugin builds increment `cmake/BuildNumber.txt`; discard incidental local increments.
