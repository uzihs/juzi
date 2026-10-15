# Automated Testing and CI

This document describes the current testing and CI setup. The test catalogue and
maintenance guidance live in [`docs/TEST_PLAN.md`](../docs/TEST_PLAN.md).

## Local verification

Run the platform-specific CI script from the repository root after changing code:

- Linux: `scripts/ci-linux.sh`
- macOS: `scripts/ci-macos.sh`

These scripts check formatting, build distributables and tests, run CTest,
clang-tidy, sanitizers, and validate the Release VST3 with pluginval. See each
script's `--help` output for prerequisites. Plugin builds increment
`cmake/BuildNumber.txt`; the scripts restore its original value.

## GitHub Actions

`.github/workflows/ci.yml` runs for opened, synchronized, and reopened pull
requests. It currently provides:

- clang-format 18 checks for project C++.
- Linux builds of the VST3, standalone application, and `JuziTest`.
- Linux clang-tidy and ASan/UBSan jobs.
- CTest runs under Xvfb.
- Release VST3 validation with pluginval at strictness level 10.

GitHub Actions currently covers Linux only. Use the local macOS CI script for
macOS-specific formats and checks.

## Adding tests

`JuziTest` uses an explicit source list in `test/CMakeLists.txt`; add each new
test source there so it is compiled and discovered by CTest. Update
`docs/TEST_PLAN.md` when test coverage changes.
