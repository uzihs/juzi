#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
pluginval_version="v1.0.4"
pluginval_dir="$repo_root/build/local-ci/pluginval"
pluginval="$pluginval_dir/pluginval.app/Contents/MacOS/pluginval"
jobs="${JUZI_BUILD_JOBS:-2}"

usage()
{
    cat <<'EOF'
Run Juzi's macOS CI checks locally.

Usage: scripts/ci-macos.sh

Requires macOS, CMake 3.25+, Xcode Command Line Tools, clang-tidy 21,
clang-format 18, curl, unzip, Rust (cargo with rustfmt and clippy) for
Tools/play_midi, and JUCE's macOS build dependencies.
Install LLVM tools with Homebrew (brew install llvm@18 llvm@21); if Homebrew keeps
them keg-only, the script will locate them in the formula's bin directory.
Only this local workflow uses clang-tidy 21; CI remains on version 18.

The script runs formatting, the play_midi Rust checks and tests,
universal Debug plugin/standalone and test builds,
CTest, the live MIDI tests (play_midi playing into Juzi over CoreMIDI),
clang-tidy, an ASan/UBSan build and CTest run, then a Release VST3 build
and pluginval validation. Build outputs and pluginval logs are kept under
ignored build/ directories. The tracked build number is restored on exit.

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

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "This script is for macOS." >&2
    exit 1
fi

llvm_bin=""
if command -v brew >/dev/null 2>&1; then
    llvm_prefix="$(brew --prefix llvm@18 2>/dev/null || true)"
    if [[ -n "$llvm_prefix" ]]; then
        llvm_bin="$llvm_prefix/bin"
    fi
fi

find_tool()
{
    local name="$1"
    if command -v "$name" >/dev/null 2>&1; then
        command -v "$name"
    elif [[ -n "$llvm_bin" && -x "$llvm_bin/$name" ]]; then
        printf '%s\n' "$llvm_bin/$name"
    else
        echo "Required tool '$name' not found. Install it and ensure it is on PATH." >&2
        if [[ "$name" == clang-* || "$name" == clang++-* ]]; then
            echo "LLVM 18 can be installed with: brew install llvm@18" >&2
        fi
        exit 1
    fi
}

find_llvm18_tool()
{
    local versioned_name="$1"
    local homebrew_name="$2"

    if command -v "$versioned_name" >/dev/null 2>&1; then
        command -v "$versioned_name"
    elif [[ -n "$llvm_bin" && -x "$llvm_bin/$versioned_name" ]]; then
        printf '%s\n' "$llvm_bin/$versioned_name"
    elif [[ -n "$llvm_bin" && -x "$llvm_bin/$homebrew_name" ]]; then
        # Homebrew versions the LLVM formula but not the binaries in its keg.
        printf '%s\n' "$llvm_bin/$homebrew_name"
    else
        echo "Required LLVM 18 tool '$versioned_name' not found." >&2
        echo "Install it with: brew install llvm@18" >&2
        exit 1
    fi
}

clang_format="$(find_llvm18_tool clang-format-18 clang-format)"
llvm21_prefix="$(brew --prefix llvm@21)"
clang_tidy="$llvm21_prefix/bin/clang-tidy"
if [[ ! -x "$clang_tidy" ]]; then
    echo "Local macOS analysis requires clang-tidy 21. Install it with: brew install llvm@21" >&2
    exit 1
fi
for tool in cmake ctest curl unzip git cargo; do
    find_tool "$tool" >/dev/null
done

if [[ ! "$jobs" =~ ^[1-9][0-9]*$ ]]; then
    echo "JUZI_BUILD_JOBS must be a positive integer." >&2
    exit 2
fi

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

echo "== macOS Debug build and tests =="
cmake --preset default -DJUZI_ENABLE_CLANG_TIDY=OFF -DJUZI_ENABLE_SANITIZERS=OFF
cmake --build build --target Juzi_All JuziTest --parallel "$jobs"
ctest --preset default

echo "== Live MIDI (play_midi to Juzi) =="
(cd "$repo_root/Tools/play_midi" && cargo build --locked)
env JUZI_PLAY_MIDI="$repo_root/Tools/play_midi/target/debug/play_midi" JUZI_TEST_REQUIRE_MIDI=1 \
    "$repo_root/build/test/JuziTest" --gtest_filter='LiveMidi.*'

echo "== clang-tidy =="
cmake --preset default -B "$repo_root/build/clang-tidy" \
    -DCMAKE_C_COMPILER=/usr/bin/clang \
    -DCMAKE_CXX_COMPILER=/usr/bin/clang++ \
    -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" \
    -DCMAKE_OSX_SYSROOT="$(xcrun --sdk macosx --show-sdk-path)" \
    -DJUZI_CLANG_TIDY="$clang_tidy" \
    -DJUZI_ENABLE_CLANG_TIDY=ON \
    -DJUZI_ENABLE_SANITIZERS=OFF
cmake --build "$repo_root/build/clang-tidy" --target juzi_clang_tidy --parallel "$jobs"

echo "== ASan/UBSan build and tests =="
cmake --preset default -B "$repo_root/sanitizer-build" \
    -DCMAKE_C_COMPILER=/usr/bin/clang \
    -DCMAKE_CXX_COMPILER=/usr/bin/clang++ \
    -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" \
    -DJUZI_ENABLE_CLANG_TIDY=OFF \
    -DJUZI_ENABLE_SANITIZERS=ON
cmake --build "$repo_root/sanitizer-build" --target Juzi_Standalone JuziTest --parallel "$jobs"
env ASAN_OPTIONS=halt_on_error=1 \
    UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
    ctest --test-dir "$repo_root/sanitizer-build" --output-on-failure

echo "== Release VST3 pluginval validation =="
mkdir -p "$pluginval_dir"
if [[ ! -x "$pluginval" ]]; then
    curl --fail --location --silent --show-error \
        "https://github.com/Tracktion/pluginval/releases/download/${pluginval_version}/pluginval_macOS.zip" \
        --output "$pluginval_dir/pluginval.zip"
    unzip -q -o "$pluginval_dir/pluginval.zip" -d "$pluginval_dir"
    chmod +x "$pluginval"
fi
cmake --preset release
cmake --build release-build --config Release --target Juzi_VST3 --parallel "$jobs"
plugin="$(find release-build -name Juzi.vst3 -print -quit)"
if [[ -z "$plugin" ]]; then
    echo "Could not find the built Juzi VST3 plugin." >&2
    exit 1
fi
"$pluginval" \
    --strictness-level 10 \
    --random-seed 12345 \
    --skip-gui-tests \
    --output-dir "$pluginval_dir" \
    --output-filename Juzi-VST3.log \
    --validate "$plugin" 2>&1 | tee "$pluginval_dir/Juzi-VST3-console.log"

echo "All macOS CI checks passed."
