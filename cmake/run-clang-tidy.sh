#!/usr/bin/env bash
# Runs clang-tidy (the command line is passed as arguments) and drops clang's "N warnings generated."
# totals. They count diagnostics in JUCE and system headers that the header filter already hides, so
# they read as warnings that are never shown. Real findings and the exit status pass through.
set -euo pipefail
"$@" 2> >(grep -v -E '^[0-9]+ warnings? generated\.$' >&2)
