#!/bin/sh
# Signs one bundle and strips the metadata that makes Gatekeeper complain.
#
# Called by the CMake post-build step for every format, and by sign.sh.
#
#   ./scripts/sign-one.sh /path/to/Thing.app
#
set -u

path="${1:-}"
[ -n "$path" ] || exit 0
[ -e "$path" ] || exit 0

IDENTITY="${CODESIGN_IDENTITY:--}"

# Finder / iCloud metadata makes codesign refuse the bundle, and quarantine is
# what Gatekeeper acts on. Clear everything, retry a few times because Finder
# can re-tag files inside an iCloud-managed folder.
for attempt in 1 2 3; do
    xattr -cr "$path" 2>/dev/null
    dot_clean -m "$path" 2>/dev/null
    find "$path" -name ".DS_Store" -delete 2>/dev/null

    if codesign --force --deep --sign "$IDENTITY" --timestamp=none "$path" >/dev/null 2>&1; then
        exit 0
    fi
    if codesign --force --deep --sign - --timestamp=none "$path" >/dev/null 2>&1; then
        exit 0
    fi
    sleep 0.2
done

# Every attempt failed. Do not let the caller assume the bundle is signed:
# install.sh and the CMake post-build step rely on this status.
echo "could not sign $path after 3 attempts" >&2
exit 1
