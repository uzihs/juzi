# Contributing to Juzi

Thanks for your interest in Juzi! Bug reports, ideas and pull requests are welcome.

## Reporting issues

Open a GitHub issue with:

- what you did, what you expected, and what happened instead;
- your OS, the plugin format (VST3, AU or Standalone) and your host/DAW;
- the Juzi version (shown in the plugin UI) and, if relevant, the preset you used.

## Building

See the [README](README.md). In short:

```bash
cmake --preset default
cmake --build build --target Juzi_All JuziTest --parallel 2
```

## Before opening a pull request

Plugin builds increment `cmake/BuildNumber.txt`. Discard that change before you run the
local CI scripts, which refuse to start while the file is modified, and do not commit it:

```bash
git restore --staged --worktree cmake/BuildNumber.txt
```

Then run the local CI script for your platform from the repository root; it checks
formatting, builds, tests, clang-tidy, sanitizers and pluginval (see `--help` for
prerequisites):

- Linux: `scripts/ci-linux.sh`
- macOS: `scripts/ci-macos.sh`

Guidelines:

- Format project C++ in `juzi/` and `test/` with clang-format 18 and the root
  `.clang-format`. Do not reformat JUCE or other third-party code.
- Keep the audio thread real-time safe: no allocations, locks or blocking calls in
  `processBlock`.
- Add or update GoogleTest tests for DSP, parameter and state changes.
- If the pull request fixes an issue, start its title with `[Fixes issue #<number>]`.

## License

By contributing, you agree that your contributions are licensed under the
[GNU Affero General Public License v3.0 or later](LICENSE), the same licence as the
project.
