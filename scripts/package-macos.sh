#!/bin/sh
# Builds and stages a macOS preview package.
#
#   ./scripts/package-macos.sh
#   ./scripts/package-macos.sh --slim
#   ./scripts/package-macos.sh --with-windows /path/to/Kusic-Auto-Tune-Suite-Windows-x64-1.2.0
#   VERSION=1.2.0 ./scripts/package-macos.sh
#
#   --slim           leave KeyFinder out (Pitch Correction only, smaller ZIP)
#   --no-standalone  ship only the AU + VST3 bundles, no .app
#   --with-windows   also include a Windows folder produced by
#                    scripts/package-windows.ps1 on a Windows machine, and name
#                    the ZIP "-macOS+Windows-". Refuses to run if that folder
#                    does not contain real VST3 binaries.
#
# This is deliberately labelled UNNOTARIZED-PREVIEW. It does not publish, upload
# or sign with a Developer ID.
set -eu

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/scripts/env.sh"
cd "$ROOT"

usage() {
    sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'
}

SLIM=0
NO_STANDALONE=0
WINDOWS_DIR=""

while [ $# -gt 0 ]; do
    case "$1" in
        --slim) SLIM=1 ;;
        --no-standalone) NO_STANDALONE=1 ;;
        --with-windows)
            shift
            WINDOWS_DIR="${1:-}"
            if [ -z "$WINDOWS_DIR" ] || [ ! -d "$WINDOWS_DIR" ]; then
                echo "--with-windows needs an existing staged Windows folder" >&2
                exit 1
            fi
            ;;
        -h|--help) usage; exit 0 ;;
        *) echo "unknown option: $1" >&2; usage >&2; exit 1 ;;
    esac
    shift
done

VERSION="${VERSION:-1.2.0}"
ART="$ROOT/build/Kusic4ntares_artefacts/Release"
KEY_ART="$ROOT/build/REATechKeyFinder_artefacts/Release"

PITCH_AU="$ART/AU/Kusic Auto-Tune Suite.component"
PITCH_VST3="$ART/VST3/Kusic Auto-Tune Suite.vst3"
PITCH_APP="$ART/Standalone/Kusic Auto-Tune Suite.app"
KEY_AU="$KEY_ART/AU/Kusic KeyFinder.component"
KEY_VST3="$KEY_ART/VST3/Kusic KeyFinder.vst3"
KEY_APP="$KEY_ART/Standalone/Kusic KeyFinder.app"

# Stage outside the iCloud-managed checkout: FinderInfo can be re-applied to
# files in this folder and makes codesign --verify fail on otherwise valid
# bundles. The finished ZIP is moved into dist/.
if [ "$SLIM" -eq 1 ]; then
    SUFFIX="-Slim"
    LABEL="Pitch Correction only"
else
    SUFFIX=""
    LABEL="Pitch Correction + KeyFinder"
fi
[ "$NO_STANDALONE" -eq 1 ] && LABEL="$LABEL (AU + VST3)"

if [ -n "$WINDOWS_DIR" ]; then
    PLATFORMS="macOS+Windows"
else
    PLATFORMS="macOS"
fi

STAGE="${TMPDIR:-/tmp}/Kusic-Auto-Tune-Suite-$PLATFORMS-$VERSION$SUFFIX"
ZIP="$ROOT/dist/Kusic-Auto-Tune-Suite-$VERSION-$PLATFORMS$SUFFIX.zip"

require_artifacts() {
    for f in "$@"; do
        if [ ! -e "$f" ]; then
            echo "missing build artifact: $f" >&2
            echo "build first: cmake --build build -j 8" >&2
            exit 1
        fi
    done
}

if [ "$SLIM" -eq 1 ]; then
    if [ "$NO_STANDALONE" -eq 1 ]; then
        require_artifacts "$PITCH_AU" "$PITCH_VST3"
    else
        require_artifacts "$PITCH_AU" "$PITCH_VST3" "$PITCH_APP"
    fi
elif [ "$NO_STANDALONE" -eq 1 ]; then
    require_artifacts "$PITCH_AU" "$PITCH_VST3" "$KEY_AU" "$KEY_VST3"
else
    require_artifacts "$PITCH_AU" "$PITCH_VST3" "$PITCH_APP" \
                     "$KEY_AU" "$KEY_VST3" "$KEY_APP"
fi

rm -rf "$STAGE"
mkdir -p "$STAGE/Pitch Correction/AU" "$STAGE/Pitch Correction/VST3"

# ditto preserves bundle metadata, symlinks and resource forks.
ditto "$PITCH_AU"   "$STAGE/Pitch Correction/AU/Kusic Auto-Tune Suite.component"
ditto "$PITCH_VST3" "$STAGE/Pitch Correction/VST3/Kusic Auto-Tune Suite.vst3"

if [ "$NO_STANDALONE" -eq 0 ]; then
    mkdir -p "$STAGE/Pitch Correction/Standalone"
    ditto "$PITCH_APP" "$STAGE/Pitch Correction/Standalone/Kusic Auto-Tune Suite.app"
fi

if [ "$SLIM" -eq 0 ]; then
    mkdir -p "$STAGE/KeyFinder/AU" "$STAGE/KeyFinder/VST3"
    ditto "$KEY_AU"   "$STAGE/KeyFinder/AU/Kusic KeyFinder.component"
    ditto "$KEY_VST3" "$STAGE/KeyFinder/VST3/Kusic KeyFinder.vst3"
    if [ "$NO_STANDALONE" -eq 0 ]; then
        mkdir -p "$STAGE/KeyFinder/Standalone"
        ditto "$KEY_APP" "$STAGE/KeyFinder/Standalone/Kusic KeyFinder.app"
    fi
fi

WINDOWS_NOTE="none"
if [ -n "$WINDOWS_DIR" ]; then
    # A Windows folder must contain real built binaries, not an empty skeleton.
    if [ -z "$(find "$WINDOWS_DIR" -type f \( -name '*.exe' -o -name '*.vst3' \) \
                -size +1M 2>/dev/null | head -1)" ]; then
        echo "no built Windows VST3 binaries found under $WINDOWS_DIR" >&2
        echo "run scripts/package-windows.ps1 on a Windows machine first" >&2
        rm -rf "$STAGE"
        exit 1
    fi
    mkdir -p "$STAGE/Windows"
    ditto "$WINDOWS_DIR" "$STAGE/Windows"
    cp "$ROOT/distribution/README-Windows.txt" "$STAGE/README-Windows.txt"
    WINDOWS_NOTE="included from $WINDOWS_DIR"
fi

cp "$ROOT/distribution/README-macOS.txt" "$STAGE/README-macOS.txt"
cp "$ROOT/distribution/THIRD-PARTY-NOTICES.txt" "$STAGE/THIRD-PARTY-NOTICES.txt"
cp "$ROOT/distribution/LICENSING-PENDING.txt" "$STAGE/LICENSING-PENDING.txt"
cp "$ROOT/distribution/JUCE-LICENSE.md" "$STAGE/JUCE-LICENSE.md"

if [ -n "$WINDOWS_DIR" ]; then
    {
        echo "Kusic Auto-Tune Suite / Kusic KeyFinder - preview package"
        echo
        echo "This archive has both platforms in it. You only need your own."
        echo
        echo "  On a Mac     -> read README-macOS.txt, then use the folder"
        echo "                  'Pitch Correction' (ignore the Windows folder)."
        echo "  On Windows   -> read README-Windows.txt, then use the folder"
        echo "                  'Windows' (ignore the macOS bundles)."
        echo
        echo "Version: $VERSION"
        echo "Contents: $LABEL"
    } > "$STAGE/README.txt"
fi

{
    echo "Kusic Auto-Tune Suite / Kusic KeyFinder"
    echo "Version: $VERSION"
    echo "Build date: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
    echo "Contents: $LABEL"
    echo "Platforms: $PLATFORMS"
    echo "Architectures: $(lipo -archs "$PITCH_VST3/Contents/MacOS/Kusic Auto-Tune Suite" 2>/dev/null || echo unknown)"
    echo "Minimum macOS: 11.0"
    echo "AU: aufx / Pch1 / REAt"
    echo "VST3: Kusic Auto-Tune Suite"
    echo "Windows artifacts: $WINDOWS_NOTE"
    echo "Signature: ad-hoc unless CODESIGN_IDENTITY was used"
    echo "Notarized: no"
} > "$STAGE/VERSION.txt"

# Re-strip Finder/iCloud metadata and re-sign the staged copies. A bundle copied
# out of this checkout can otherwise carry FinderInfo and fail codesign --strict.
sign_staged() {
    while IFS= read -r b; do
        [ -n "$b" ] || continue
        "$ROOT/scripts/sign-one.sh" "$b"
        if ! codesign --verify --deep --strict "$b" >/dev/null 2>&1; then
            echo "signature verification failed for $b" >&2
            exit 1
        fi
    done <<EOF
$STAGED
EOF
}

STAGED="$STAGE/Pitch Correction/AU/Kusic Auto-Tune Suite.component
$STAGE/Pitch Correction/VST3/Kusic Auto-Tune Suite.vst3"
if [ "$NO_STANDALONE" -eq 0 ]; then
    STAGED="$STAGED
$STAGE/Pitch Correction/Standalone/Kusic Auto-Tune Suite.app"
fi
if [ "$SLIM" -eq 0 ]; then
    STAGED="$STAGED
$STAGE/KeyFinder/AU/Kusic KeyFinder.component
$STAGE/KeyFinder/VST3/Kusic KeyFinder.vst3"
    if [ "$NO_STANDALONE" -eq 0 ]; then
        STAGED="$STAGED
$STAGE/KeyFinder/Standalone/Kusic KeyFinder.app"
    fi
fi

sign_staged

# Report but do not pretend ad-hoc means notarized.
echo "Signature status:"
while IFS= read -r b; do
    [ -n "$b" ] || continue
    printf '  %s: ' "$(basename "$b")"
    codesign -dv "$b" 2>&1 | awk -F= '/Signature/{print $2; found=1} END{if(!found) print "unknown"}'
done <<EOF
$STAGED
EOF

rm -f "$ZIP" "$ZIP.sha256"
ditto -c -k --sequesterRsrc --keepParent "$STAGE" "$ZIP"
shasum -a 256 "$ZIP" > "$ZIP.sha256"

# Clean old checkout-local staging directories from earlier script versions.
rm -rf "$ROOT/dist/REA-Tech-macOS-$VERSION" "$ROOT/dist/REA-Tech-macOS-$VERSION-Slim"

echo
echo "contents: $LABEL"
echo "staged:   $STAGE (temporary)"
echo "package:  $ZIP"
cat "$ZIP.sha256"
echo
echo "NOT RELEASE-READY: ad-hoc signature, no notarization, licensing pending."
