#!/usr/bin/env bash
# Slice 075: Package Aurora.app via macdeployqt and verify no absolute dylib paths remain.
set -euo pipefail

APP_BUNDLE="${1:?Usage: bundle-macos.sh <path/to/Aurora.app>}"
MACDEPLOYQT="${MACDEPLOYQT:-macdeployqt}"

"${MACDEPLOYQT}" "${APP_BUNDLE}" -qmldir=src/ui/qml -always-overwrite

echo "=== Verifying dylib install names via otool -L ==="
for bin in "${APP_BUNDLE}/Contents/MacOS/"*; do
    otool -L "${bin}"
    if otool -L "${bin}" | grep -E "(/Users/|/opt/homebrew/|/usr/local/Cellar/)" >/dev/null; then
        echo "ERROR: Absolute build/Homebrew path found in ${bin}" >&2
        exit 1
    fi
done
echo "macOS bundle dylib verification PASSED."
