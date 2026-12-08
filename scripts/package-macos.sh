#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
jobs="${JUZI_BUILD_JOBS:-3}"
version="${1:-}"

usage()
{
    cat <<'EOF'
Build Juzi's universal Release app, AU, and VST3 and create a macOS installer.

Usage: scripts/package-macos.sh [MAJOR.MINOR.PATCH]

Requires macOS, CMake 3.25+, Xcode Command Line Tools (including pkgbuild),
and JUCE's build dependencies. Run from any directory.

The package version defaults to the configured project version. An explicit
version overrides only the installer version, matching the release-tag workflow.
Output: release-build/Juzi-macOS.pkg (replaces an existing package).

The unsigned, unnotarized installer contains:
  /Applications/Juzi.app
  /Library/Audio/Plug-Ins/Components/Juzi.component
  /Library/Audio/Plug-Ins/VST3/Juzi.vst3
  /Library/Application Support/Juzi/ (licence and third-party notices)

The script does not install the package. JUCE's build may copy plugins into
your user plugin folders. The existing tracked build number is restored on exit.
Set JUZI_BUILD_JOBS to change the parallel build job count (default: 3).
EOF
}

if [[ "$version" == "--help" || "$version" == "-h" ]]; then
    usage
    exit 0
elif [[ $# -gt 1 || ( $# -eq 1 && ! "$version" =~ ^[0-9]+(\.[0-9]+){2}$ ) ]]; then
    usage >&2
    exit 2
fi

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "This script is for macOS." >&2
    exit 1
fi
if [[ ! "$jobs" =~ ^[1-9][0-9]*$ ]]; then
    echo "JUZI_BUILD_JOBS must be a positive integer." >&2
    exit 2
fi
for tool in cmake pkgbuild mktemp cp sed perl grep; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "Required tool '$tool' not found. See scripts/package-macos.sh --help." >&2
        exit 1
    fi
done

staging="$(mktemp -d "${TMPDIR:-/tmp}/juzi-package.XXXXXX")"
build_number="$repo_root/cmake/BuildNumber.txt"
cp "$build_number" "$staging/BuildNumber.txt"
cleanup()
{
    cp "$staging/BuildNumber.txt" "$build_number"
    rm -r -- "$staging"
}
trap cleanup EXIT

cd "$repo_root"
cmake --preset release -DJUZI_ENABLE_CLANG_TIDY=OFF -DJUZI_ENABLE_SANITIZERS=OFF -DJUZI_ENABLE_COVERAGE=OFF
if [[ -z "$version" ]]; then
    version="$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' release-build/CMakeCache.txt)"
fi
if [[ ! "$version" =~ ^[0-9]+(\.[0-9]+){2}$ ]]; then
    echo "Package version must use MAJOR.MINOR.PATCH format; got '$version'." >&2
    exit 1
fi
cmake --build release-build --config Release --target Juzi_All --parallel "$jobs"

artifacts="$repo_root/release-build/Juzi_artefacts/Release"
package_root="$staging/root"
mkdir -p "$package_root/Applications" \
    "$package_root/Library/Audio/Plug-Ins/Components" \
    "$package_root/Library/Audio/Plug-Ins/VST3"

stage_artifact()
{
    local source="$artifacts/$1"
    if [[ ! -d "$source" ]]; then
        echo "Could not find built artifact: $source" >&2
        exit 1
    fi
    cp -R "$source" "$package_root/$2/"
}

stage_artifact "Standalone/Juzi.app" "Applications"
stage_artifact "AU/Juzi.component" "Library/Audio/Plug-Ins/Components"
stage_artifact "VST3/Juzi.vst3" "Library/Audio/Plug-Ins/VST3"

# AGPLv3 requires a copy of the licence with every conveyed binary. Installing it
# beside the bundles, rather than inside them, keeps their code signatures intact.
license_dir="$package_root/Library/Application Support/Juzi"
mkdir -p "$license_dir"
cp "$repo_root/LICENSE" "$license_dir/LICENSE"
cp "$repo_root/README.md" "$license_dir/README.md"

juce_dir="$repo_root/libs/juce"
for notice in \
    "LICENSE.md" \
    "modules/juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt" \
    "modules/juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt" \
    "modules/juce_audio_formats/codecs/flac/Flac Licence.txt" \
    "modules/juce_audio_formats/codecs/oggvorbis/Ogg Vorbis Licence.txt" \
    "modules/juce_graphics/image_formats/jpglib/README" \
    "modules/juce_graphics/image_formats/pnglib/LICENSE" \
    "modules/juce_core/zip/zlib/README" \
    "modules/juce_graphics/fonts/harfbuzz/COPYING" \
    "modules/juce_graphics/unicode/sheenbidi/LICENSE" \
    "modules/juce_graphics/drawables/lunasvg/LICENSE" \
    "modules/juce_graphics/drawables/lunasvg/plutovg/LICENSE"; do
    mkdir -p "$license_dir/JUCE/$(dirname "$notice")"
    cp "$juce_dir/$notice" "$license_dir/JUCE/$notice"
done

# pkgbuild marks bundles relocatable by default, so Installer redirects each one
# to any existing bundle with the same identifier. JUCE gives the app, AU, and
# VST3 the same identifier, so upgrading over an installed copy fails.
component_plist="$staging/components.plist"
pkgbuild --analyze --root "$package_root" "$component_plist"
perl -0pi -e 's{(<key>BundleIsRelocatable</key>\s*)<true/>}{$1<false/>}g' "$component_plist"
if grep -A1 '<key>BundleIsRelocatable</key>' "$component_plist" | grep -q '<true/>'; then
    echo "Could not disable bundle relocation in $component_plist." >&2
    exit 1
fi

pkgbuild \
    --root "$package_root" \
    --component-plist "$component_plist" \
    --identifier com.juziaudio.juzi \
    --version "$version" \
    --install-location / \
    "$staging/Juzi-macOS.pkg"
mv -f "$staging/Juzi-macOS.pkg" "$repo_root/release-build/Juzi-macOS.pkg"
echo "Created $repo_root/release-build/Juzi-macOS.pkg (version $version)."
