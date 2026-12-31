#!/usr/bin/env bash
# Slice 189: Create a distributable macOS .dmg from a bundled .app, with optional codesign + notarization.
set -euo pipefail

APP_BUNDLE="${1:?Usage: create-dmg.sh <path/to/aurora_desktop.app> <output.dmg>}"
DMG_OUT="${2:?Usage: create-dmg.sh <path/to/aurora_desktop.app> <output.dmg>}"
REQUIRE_SIGNED="${REQUIRE_SIGNED:-0}"

if [[ ! -d "${APP_BUNDLE}" ]]; then
    echo "ERROR: App bundle not found: ${APP_BUNDLE}" >&2
    exit 1
fi

if [[ -n "${APPLE_DEVELOPER_ID:-}" ]]; then
    echo "=== Signing ${APP_BUNDLE} with Developer ID ==="
    codesign --force --deep --options runtime --timestamp \
        --entitlements packaging/macos/Aurora.entitlements \
        --sign "${APPLE_DEVELOPER_ID}" "${APP_BUNDLE}"
    codesign --verify --deep --strict --verbose=2 "${APP_BUNDLE}"
elif [[ "${REQUIRE_SIGNED}" == "1" ]]; then
    echo "ERROR: APPLE_DEVELOPER_ID is required when REQUIRE_SIGNED=1" >&2
    exit 1
fi

STAGING_DIR="$(mktemp -d)"
trap 'rm -rf "${STAGING_DIR}"' EXIT
cp -R "${APP_BUNDLE}" "${STAGING_DIR}/Aurora Player.app"
ln -s /Applications "${STAGING_DIR}/Applications"

mkdir -p "$(dirname "${DMG_OUT}")"
rm -f "${DMG_OUT}"
hdiutil create -volname "Aurora Player" -srcfolder "${STAGING_DIR}" -ov -format UDZO "${DMG_OUT}"

if [[ -n "${APPLE_DEVELOPER_ID:-}" ]]; then
    codesign --force --timestamp --sign "${APPLE_DEVELOPER_ID}" "${DMG_OUT}"
    if [[ -n "${APPLE_NOTARY_KEY_ID:-}" && -n "${APPLE_NOTARY_ISSUER_ID:-}" && -n "${APPLE_NOTARY_KEY_PATH:-}" ]]; then
        echo "=== Submitting DMG for Apple notarization ==="
        xcrun notarytool submit "${DMG_OUT}" \
            --key "${APPLE_NOTARY_KEY_PATH}" \
            --key-id "${APPLE_NOTARY_KEY_ID}" \
            --issuer "${APPLE_NOTARY_ISSUER_ID}" \
            --wait
        xcrun stapler staple "${DMG_OUT}"
    fi
fi

echo "macOS DMG ready: ${DMG_OUT}"
