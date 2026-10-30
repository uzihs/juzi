#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
pluginval_version="v1.0.4"
pluginval_dir="$repo_root/build/local-ci/pluginval"
pluginval="$pluginval_dir/pluginval"
jobs="${JUZI_BUILD_JOBS:-2}"

usage()
{
    cat <<'EOF'
Run Juzi's Linux CI checks locally.

Usage: scripts/ci-linux.sh

Requires x86_64 Linux, CMake 3.25+, a C/C++20 toolchain, clang 18,
clang-tidy 18, clang-format 18, curl, unzip, git, xvfb-run, xauth, and Rust
(cargo with rustfmt and clippy) for Tools/play_midi.
On Ubuntu 24.04, install the build dependencies with:
  sudo apt-get update
  sudo apt-get install --yes build-essential cmake clang-18 clang-tidy-18 \
    clang-format-18 curl unzip git xvfb xauth libasound2-dev libfontconfig1-dev \
    libfreetype6-dev libglu1-mesa-dev libgtk-3-dev libjack-jackd2-dev \
    libwebkit2gtk-4.1-dev libx11-dev libxcomposite-dev libxcursor-dev \
    libxext-dev libxinerama-dev libxrandr-dev libxrender-dev

The script runs formatting, the play_midi Rust checks and tests,
Debug VST3/standalone and test builds, CTest, the live MIDI tests
(play_midi playing into Juzi; skipped without the ALSA sequencer, /dev/snd/seq),
clang-tidy, an ASan/UBSan build and CTest run, then a Release VST3 build
and pluginval validation. Tests and pluginval run under a virtual display.
Build outputs and pluginval logs are kept under ignored build/ directories.
The tracked build number is restored on exit.

Set JUZI_BUILD_JOBS to change the parallel build job count (default: 2).
EOF
}

if [[ "${1:-}" == "--help" || "${1:-}" == "-h" ]]; then
    usage
    exit 0
elif [[ $# -gt 0 ]]; then
    usage >&2
    exit 2
fi

if [[ "$(uname -s)" != "Linux" ]]; then
    echo "This script is for Linux." >&2
    exit 1
fi
if [[ "$(uname -m)" != "x86_64" ]]; then
    echo "The pluginval Linux release requires x86_64." >&2
    exit 1
fi

find_tool()
{
    local name="$1"
    if command -v "$name" >/dev/null 2>&1; then
        command -v "$name"
    else
        echo "Required tool '$name' not found. See --help for dependencies." >&2
        exit 1
    fi
}

if [[ ! "$jobs" =~ ^[1-9][0-9]*$ ]]; then
    echo "JUZI_BUILD_JOBS must be a positive integer." >&2
    exit 2
fi

clang_format="$(find_tool clang-format-18)"
clang_tidy="$(find_tool clang-tidy-18)"
clang="$(find_tool clang-18)"
clangxx="$(find_tool clang++-18)"
for tool in cmake ctest curl unzip git xvfb-run xauth cargo; do
    find_tool "$tool" >/dev/null
done

build_number="$repo_root/cmake/BuildNumber.txt"
if ! git -C "$repo_root" diff --quiet -- cmake/BuildNumber.txt ||
   ! git -C "$repo_root" diff --cached --quiet -- cmake/BuildNumber.txt; then
    echo "Commit or discard existing changes to cmake/BuildNumber.txt before running this script." >&2
    exit 1
fi

build_number_backup="$(mktemp)"
cp "$build_number" "$build_number_backup"
restore_build_number()
{
    cp "$build_number_backup" "$build_number"
    rm -f "$build_number_backup"
}
trap restore_build_number EXIT

cd "$repo_root"

echo "== Formatting =="
git ls-files -z -- 'juzi/*.h' 'juzi/*.cpp' 'test/*.h' 'test/*.cpp' \
    | xargs -0 -r "$clang_format" --dry-run --Werror

echo "== play_midi (Rust) =="
(
    cd "$repo_root/Tools/play_midi"
    cargo fmt --check
    cargo clippy --locked --all-targets -- -D warnings
    cargo test --locked
)

echo "== Linux Debug build and tests =="
cmake --preset default -DJUZI_ENABLE_CLANG_TIDY=OFF -DJUZI_ENABLE_SANITIZERS=OFF
cmake --build build --target Juzi_All JuziTest --parallel "$jobs"
xvfb-run -a env JUZI_TEST_REQUIRE_DISPLAY=1 ctest --preset default

echo "== Live MIDI (play_midi to Juzi) =="
if [[ -e /dev/snd/seq ]]; then
    (cd "$repo_root/Tools/play_midi" && cargo build --locked)
    xvfb-run -a env JUZI_PLAY_MIDI="$repo_root/Tools/play_midi/target/debug/play_midi" \
        JUZI_TEST_REQUIRE_MIDI=1 "$repo_root/build/test/JuziTest" --gtest_filter='LiveMidi.*'
else
    echo "Skipped: no ALSA sequencer (/dev/snd/seq). Try: sudo modprobe snd-seq"
fi

echo "== clang-tidy =="
cmake --preset default -B "$repo_root/build/clang-tidy" \
    -DCMAKE_C_COMPILER="$clang" \
    -DCMAKE_CXX_COMPILER="$clangxx" \
    -DJUZI_CLANG_TIDY="$clang_tidy" \
    -DJUZI_ENABLE_CLANG_TIDY=ON \
    -DJUZI_ENABLE_SANITIZERS=OFF
cmake --build "$repo_root/build/clang-tidy" --target juzi_clang_tidy --parallel "$jobs"

echo "== ASan/UBSan build and tests =="
cmake --preset default -B "$repo_root/sanitizer-build" \
    -DCMAKE_C_COMPILER="$clang" \
    -DCMAKE_CXX_COMPILER="$clangxx" \
    -DJUZI_ENABLE_CLANG_TIDY=OFF \
    -DJUZI_ENABLE_SANITIZERS=ON
cmake --build "$repo_root/sanitizer-build" --target Juzi_Standalone JuziTest --parallel "$jobs"
xvfb-run -a env JUZI_TEST_REQUIRE_DISPLAY=1 \
    ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
    UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
    ctest --test-dir "$repo_root/sanitizer-build" --output-on-failure --no-tests=error

echo "== Release VST3 pluginval validation =="
mkdir -p "$pluginval_dir"
if [[ ! -x "$pluginval" ]]; then
    curl --fail --location --silent --show-error \
        "https://github.com/Tracktion/pluginval/releases/download/${pluginval_version}/pluginval_Linux.zip" \
        --output "$pluginval_dir/pluginval.zip"
    unzip -q -o "$pluginval_dir/pluginval.zip" -d "$pluginval_dir"
    chmod +x "$pluginval"
fi
cmake --preset release -DJUZI_ENABLE_CLANG_TIDY=OFF -DJUZI_ENABLE_SANITIZERS=OFF
cmake --build release-build --config Release --target Juzi_VST3 --parallel "$jobs"
plugin="$(find "$repo_root/release-build" -name Juzi.vst3 -print -quit)"
if [[ -z "$plugin" ]]; then
    echo "Could not find the built Juzi VST3 plugin." >&2
    exit 1
fi
xvfb-run -a "$pluginval" \
    --strictness-level 10 \
    --random-seed 12345 \
    --skip-gui-tests \
    --output-dir "$pluginval_dir" \
    --output-filename Juzi-VST3.log \
    --validate "$plugin" 2>&1 | tee "$pluginval_dir/Juzi-VST3-console.log"

echo "All Linux CI checks passed."
