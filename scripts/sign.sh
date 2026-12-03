#!/bin/sh
# Removes the quarantine / Finder metadata that macOS attaches to files copied
# out of an iCloud-managed folder, and signs every bundle.
#
# Without this, macOS shows a "cannot verify ... move to trash" dialog and the
# VST3 refuses to load.
#
#   ./scripts/sign.sh                    sign installed + build artefacts
#   CODESIGN_IDENTITY="Developer ID Application: ..." ./scripts/sign.sh
#
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ART="$ROOT/build/Kusic4ntares_artefacts/Release"

TARGETS="
$HOME/Library/Audio/Plug-Ins/Components/REA Tech Pitch Correction.component
$HOME/Library/Audio/Plug-Ins/VST3/REA Tech Pitch Correction.vst3
$HOME/Library/Audio/Plug-Ins/Components/REA Tech KeyFinder.component
$HOME/Library/Audio/Plug-Ins/VST3/REA Tech KeyFinder.vst3
$ART/AU/REA Tech Pitch Correction.component
$ART/VST3/REA Tech Pitch Correction.vst3
$ROOT/build/REATechKeyFinder_artefacts/Release/AU/REA Tech KeyFinder.component
$ROOT/build/REATechKeyFinder_artefacts/Release/VST3/REA Tech KeyFinder.vst3
$ART/Standalone/REA Tech Pitch Correction.app
$ROOT/build/REATechKeyFinder_artefacts/Release/Standalone/REA Tech KeyFinder.app
"

echo "$TARGETS" | while IFS= read -r path; do
    [ -n "$path" ] || continue
    [ -e "$path" ] || continue

    "$ROOT/scripts/sign-one.sh" "$path"

    if codesign --verify --deep --strict "$path" 2>/dev/null; then
        echo "signed   $path"
    else
        echo "WARNING  signature check failed for $path"
    fi
done

echo
echo "Quarantine cleared and bundles signed."
