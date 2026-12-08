![Juzi synth user interface](docs/images/juzi-screenshot.jpg)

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

The standalone app uses the original Dual Waves artwork in
[`resources/juzi-icon.svg`](resources/juzi-icon.svg), matching the UI's navy,
orange, and blue palette. JUCE's `ICON_BIG` build setting generates the required
app-icon resolutions from this vector source, including the macOS bundle icon.
After changing the artwork, reconfigure CMake and rebuild the standalone target.

## Creating a macOS release

Push a version tag in `vMAJOR.MINOR.PATCH` format to trigger the macOS release workflow:

```bash
git tag v0.4.0
git push origin v0.4.0
```

The workflow builds the AU, VST3, and standalone targets, packages them into
`Juzi-macOS.pkg`, and attaches the installer to a GitHub Release. It also creates
or updates the repository's `Release` label. Use a new version tag for each release.

To create the same installer locally on macOS, without pushing a tag:

```bash
scripts/package-macos.sh          # defaults to the project's version
scripts/package-macos.sh 0.4.0    # explicit installer version, like a release tag
```

The workflow and local command share this script. It configures the Release preset,
builds universal AU, VST3, and standalone products, and writes
`release-build/Juzi-macOS.pkg`. The installer targets `/Applications` and the
system AU/VST3 plugin folders; the script does not install it. The package is
unsigned and unnotarized, matching the existing workflow. An explicit version
changes the installer metadata, not the app's compiled version.
Temporary staging files are cleaned up and the existing build number is restored,
including uncommitted edits. As with normal JUCE builds, plugins may be copied to
your user plugin folders during the build. Set `JUZI_BUILD_JOBS` to override the
default of 3 parallel jobs. See `scripts/package-macos.sh --help` for prerequisites.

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

## Test coverage

`scripts/coverage.sh` measures how much of the project code (`juzi/`) the test suite
executes, using Clang source-based coverage:

```bash
scripts/coverage.sh
```

It configures a separate Debug build in `build/coverage` with `-DJUZI_ENABLE_COVERAGE=ON`,
builds only `JuziTest` (so `cmake/BuildNumber.txt` is untouched), runs the whole CTest
suite with the profiles of all tests merged into one file, and writes `summary.txt`,
`html/index.html` and `lcov.info` (for IDEs and Codecov) to `build/coverage/`.
Linux needs `clang-18`, `llvm-18` (for `llvm-cov-18` and `llvm-profdata-18`), `xvfb` and
`xauth` on top of JUCE's build dependencies (listed by `scripts/ci-linux.sh --help`); macOS
needs the Xcode Command Line Tools. See `scripts/coverage.sh --help`.
The `coverage` CI job runs the same script on Linux and uploads the report as the
`coverage-report` artifact. It has no coverage threshold. The macOS path of the script is
not exercised by CI.

Keep in mind when reading the numbers:

- Only `juzi/` is reported; JUCE, GoogleTest and `test/` are left out.
- `JuziTest` links the `juzi` module directly, so the VST3/AU/Standalone wrapper code is
  never covered.
- Disabled GoogleTest tests (`DISABLED_`, such as the known-issue tests) and test files
  that are not listed in `test/CMakeLists.txt` contribute nothing.
- `JUZI_ENABLE_COVERAGE` cannot be combined with `JUZI_ENABLE_SANITIZERS`: the
  allocation-counting tests skip themselves under ASan, which would under-report.
- Coverage shows which code ran, not whether the assertions would catch a regression.

## Contributing

Contributions are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

Juzi is free software: you can redistribute it and/or modify it under the terms of the
[GNU Affero General Public License v3.0](LICENSE), or (at your option) any later version.
This includes the `Tools/play_midi` helper.

Juzi is built with the [JUCE framework](https://juce.com), which is dual-licensed under
the AGPLv3 and the commercial JUCE licence; Juzi uses JUCE under the AGPLv3. Other
dependencies keep their own licences: GoogleTest (BSD-3-Clause), and the VST3 SDK (MIT)
and AudioUnit SDK (Apache-2.0) bundled with JUCE.

Juzi is based in part on the work of the Independent JPEG Group. The macOS installer
includes JUCE and third-party licence notices in `/Library/Application Support/Juzi/JUCE`.

Juzi is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without
even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
license for details.
