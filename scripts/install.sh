#!/bin/sh
# Installs the built Kusic Auto-Tune Suite plug-ins for the current user.
#
#   ./scripts/install.sh          install AU + VST3
#   ./scripts/install.sh --au     AU only
#   ./scripts/install.sh --vst3   VST3 only
#
set -e

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ART="$ROOT/build/Kusic4ntares_artefacts/Release"
KEY_ART="$ROOT/build/REATechKeyFinder_artefacts/Release"

AU_DST="$HOME/Library/Audio/Plug-Ins/Components"
VST3_DST="$HOME/Library/Audio/Plug-Ins/VST3"

PITCH_AU="$ART/AU/Kusic Auto-Tune Suite.component"
PITCH_VST3="$ART/VST3/Kusic Auto-Tune Suite.vst3"
KEY_AU="$KEY_ART/AU/Kusic KeyFinder.component"
KEY_VST3="$KEY_ART/VST3/Kusic KeyFinder.vst3"

want_au=1
want_vst3=1

for arg in "$@"; do
    case "$arg" in
        --au)   want_au=1; want_vst3=0 ;;
        --vst3) want_au=0; want_vst3=1 ;;
        *) echo "unknown option: $arg"; exit 2 ;;
    esac
done

if [ "$want_au" = 1 ]; then
    mkdir -p "$AU_DST"
    for bundle in "$PITCH_AU" "$KEY_AU"; do
        [ -d "$bundle" ] || { echo "AU build not found: $bundle"; exit 1; }
        name="$(basename "$bundle")"
        rm -rf "$AU_DST/$name"
        cp -R "$bundle" "$AU_DST/"
        echo "installed AU   -> $AU_DST/$name"
    done
fi

if [ "$want_vst3" = 1 ]; then
    mkdir -p "$VST3_DST"
    for bundle in "$PITCH_VST3" "$KEY_VST3"; do
        [ -d "$bundle" ] || { echo "VST3 build not found: $bundle"; exit 1; }
        name="$(basename "$bundle")"
        rm -rf "$VST3_DST/$name"
        cp -R "$bundle" "$VST3_DST/"
        echo "installed VST3 -> $VST3_DST/$name"
    done
fi

# Files copied out of an iCloud-managed folder inherit a quarantine tag, which
# makes macOS offer to move the plug-in to the trash and stops the VST3 loading.
"$ROOT/scripts/sign.sh"

# remove older bundle names so the DAW does not show duplicate products
for old in "$AU_DST/@kusic 4ntares.component" "$VST3_DST/@kusic 4ntares.vst3" \
           "$AU_DST/REA Tech Pitch Correction.component" \
           "$VST3_DST/REA Tech Pitch Correction.vst3" \
           "$AU_DST/REA Tech KeyFinder.component" \
           "$VST3_DST/REA Tech KeyFinder.vst3"; do
    [ -e "$old" ] && rm -rf "$old" && echo "removed legacy $(basename "$old")"
done

echo
echo "Restart your DAW (or rescan plug-ins) to pick up the new build."
