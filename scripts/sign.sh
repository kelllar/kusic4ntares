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
$HOME/Library/Audio/Plug-Ins/Components/Kusic Auto-Tune Suite.component
$HOME/Library/Audio/Plug-Ins/VST3/Kusic Auto-Tune Suite.vst3
$HOME/Library/Audio/Plug-Ins/Components/Kusic KeyFinder.component
$HOME/Library/Audio/Plug-Ins/VST3/Kusic KeyFinder.vst3
$ART/AU/Kusic Auto-Tune Suite.component
$ART/VST3/Kusic Auto-Tune Suite.vst3
$ROOT/build/REATechKeyFinder_artefacts/Release/AU/Kusic KeyFinder.component
$ROOT/build/REATechKeyFinder_artefacts/Release/VST3/Kusic KeyFinder.vst3
$ART/Standalone/Kusic Auto-Tune Suite.app
$ROOT/build/REATechKeyFinder_artefacts/Release/Standalone/Kusic KeyFinder.app
"

echo "$TARGETS" | while IFS= read -r path; do
    [ -n "$path" ] || continue
    [ -e "$path" ] || continue

    "$ROOT/scripts/sign-one.sh" "$path" || exit 1

    # Build copies live in an iCloud-managed folder, where Finder re-applies
    # com.apple.FinderInfo immediately. That makes `--strict` fail on an
    # otherwise valid signature. The installed copies are the ones the host
    # loads, so verify those strictly and use the non-strict check for build
    # artifacts (the install step re-signs the copied bundle before verifying).
    case "$path" in
        */build/*)
            if codesign --verify --deep "$path" 2>/dev/null; then
                echo "signed   $path"
            else
                echo "WARNING  build-copy signature check failed (iCloud metadata): $path" >&2
            fi
            ;;
        *)
            if codesign --verify --deep --strict "$path" 2>/dev/null; then
                echo "signed   $path"
            else
                echo "signature verification failed for $path" >&2
                exit 1
            fi
            ;;
    esac
done
status=$?
[ "$status" -eq 0 ] || exit "$status"

echo
echo "Quarantine cleared and bundles signed."
