#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
coverage_dir="$repo_root/build/coverage"
profile_dir="$coverage_dir/profiles"
profdata="$coverage_dir/juzi.profdata"
test_binary="$coverage_dir/test/JuziTest"
jobs="${JUZI_BUILD_JOBS:-2}"

usage()
{
    cat <<'EOF'
Measure Juzi's test coverage locally with Clang source-based coverage.

Usage: scripts/coverage.sh

Linux requires CMake 3.25+, clang 18, LLVM 18 (llvm-cov-18 and llvm-profdata-18),
xvfb-run, and xauth, plus JUCE's build dependencies (see scripts/ci-linux.sh --help):
  sudo apt-get install --yes clang-18 llvm-18 xvfb xauth
macOS requires CMake 3.25+ and the Xcode Command Line Tools (Apple clang, with
llvm-cov and llvm-profdata found through xcrun).

The script configures a separate Debug build in build/coverage with
-DJUZI_ENABLE_COVERAGE=ON, builds only JuziTest (the tracked
cmake/BuildNumber.txt stays untouched), and runs the whole CTest suite with
the profiles of all tests merged into one file. Linux tests run under a
virtual display. It then reports on the project code under juzi/ only; JUCE,
the tests, and GoogleTest are left out. Results are written to build/coverage/:
  summary.txt      per-file summary, also printed
  html/index.html  line-by-line report to open in a browser
  lcov.info        lcov export for IDEs and Codecov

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

if [[ ! "$jobs" =~ ^[1-9][0-9]*$ ]]; then
    echo "JUZI_BUILD_JOBS must be a positive integer." >&2
    exit 2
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

find_xcode_tool()
{
    local name="$1"
    if ! xcrun --find "$name" 2>/dev/null; then
        echo "Required tool '$name' not found. Install the Xcode Command Line Tools." >&2
        exit 1
    fi
}

for tool in cmake ctest; do
    find_tool "$tool" >/dev/null
done

case "$(uname -s)" in
    Linux)
        for tool in xvfb-run xauth; do
            find_tool "$tool" >/dev/null
        done
        clang="$(find_tool clang-18)"
        clangxx="$(find_tool clang++-18)"
        toolchain_args=(-DCMAKE_C_COMPILER="$clang" -DCMAKE_CXX_COMPILER="$clangxx")
        llvm_profdata="$(find_tool llvm-profdata-18)"
        llvm_cov="$(find_tool llvm-cov-18)"
        ;;
    Darwin)
        # The default is a universal binary, which llvm-cov could only read with -arch.
        toolchain_args=(
            -DCMAKE_C_COMPILER=/usr/bin/clang
            -DCMAKE_CXX_COMPILER=/usr/bin/clang++
            -DCMAKE_OSX_ARCHITECTURES="$(uname -m)"
        )
        llvm_profdata="$(find_xcode_tool llvm-profdata)"
        llvm_cov="$(find_xcode_tool llvm-cov)"
        ;;
    *)
        echo "This script is for Linux and macOS." >&2
        exit 1
        ;;
esac

cd "$repo_root"

echo "== Coverage build =="
cmake --preset default -B "$coverage_dir" \
    "${toolchain_args[@]}" \
    -DJUZI_ENABLE_CLANG_TIDY=OFF \
    -DJUZI_ENABLE_SANITIZERS=OFF \
    -DJUZI_ENABLE_COVERAGE=ON
cmake --build "$coverage_dir" --target JuziTest --parallel "$jobs"

echo "== Tests with coverage =="
rm -rf "$profile_dir" "$coverage_dir/html"
rm -f "$profdata" "$coverage_dir/summary.txt" "$coverage_dir/lcov.info"
# CTest runs every test in its own process; %m merges all of their profiles into one file.
export LLVM_PROFILE_FILE="$profile_dir/juzi-%m.profraw"
ctest_args=(--test-dir "$coverage_dir" --output-on-failure --no-tests=error)
if [[ "$(uname -s)" == "Linux" ]]; then
    xvfb-run -a env JUZI_TEST_REQUIRE_DISPLAY=1 ctest "${ctest_args[@]}"
else
    ctest "${ctest_args[@]}"
fi

echo "== Coverage report =="
profraw_files=("$profile_dir"/*.profraw)
if [[ ! -e "${profraw_files[0]}" ]]; then
    echo "The tests wrote no profile data to $profile_dir." >&2
    exit 1
fi
"$llvm_profdata" merge -sparse "${profraw_files[@]}" -o "$profdata"

report_args=("$test_binary" "-instr-profile=$profdata")
sources=("$repo_root/juzi")
"$llvm_cov" export "${report_args[@]}" -format=lcov "${sources[@]}" > "$coverage_dir/lcov.info"
# llvm-cov silently ignores a source filter that matches nothing and then reports every
# file (JUCE, GoogleTest, the tests). Refuse to publish that instead of a project report.
if ! SOURCE_PREFIX="SF:$repo_root/juzi/" awk '
    /^SF:/ { files++; if (index($0, ENVIRON["SOURCE_PREFIX"]) != 1) foreign++ }
    END { exit (files > 0 && foreign == 0) ? 0 : 1 }
' "$coverage_dir/lcov.info"; then
    echo "The coverage data does not match the sources under $repo_root/juzi." >&2
    exit 1
fi
"$llvm_cov" report "${report_args[@]}" "${sources[@]}" | tee "$coverage_dir/summary.txt"
"$llvm_cov" show "${report_args[@]}" -format=html "-output-dir=$coverage_dir/html" "${sources[@]}"

echo "Coverage report: $coverage_dir/html/index.html"
echo "lcov export:     $coverage_dir/lcov.info"
echo "Summary:         $coverage_dir/summary.txt"
