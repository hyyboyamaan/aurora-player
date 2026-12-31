#!/usr/bin/env bash
# Slice 190: Align, sign, and verify an Android Release APK using CI-injected keystore secrets.
set -euo pipefail

UNSIGNED_APK="${1:?Usage: sign-android-apk.sh <unsigned.apk> <signed-output.apk>}"
SIGNED_APK="${2:?Usage: sign-android-apk.sh <unsigned.apk> <signed-output.apk>}"

if [[ ! -f "${UNSIGNED_APK}" ]]; then
    echo "ERROR: Unsigned APK not found: ${UNSIGNED_APK}" >&2
    exit 1
fi

: "${ANDROID_KEYSTORE_PATH:?ERROR: ANDROID_KEYSTORE_PATH secret is required for release APK signing}"
: "${ANDROID_KEY_ALIAS:?ERROR: ANDROID_KEY_ALIAS secret is required for release APK signing}"
: "${ANDROID_KEYSTORE_PASSWORD:?ERROR: ANDROID_KEYSTORE_PASSWORD secret is required}"
: "${ANDROID_KEY_PASSWORD:?ERROR: ANDROID_KEY_PASSWORD secret is required}"

if [[ ! -f "${ANDROID_KEYSTORE_PATH}" ]]; then
    echo "ERROR: Keystore file not found: ${ANDROID_KEYSTORE_PATH}" >&2
    exit 1
fi

ANDROID_SDK_ROOT="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-}}"
BUILD_TOOLS_DIR=""
if [[ -n "${ANDROID_SDK_ROOT}" && -d "${ANDROID_SDK_ROOT}/build-tools" ]]; then
    BUILD_TOOLS_DIR="$(ls -1d "${ANDROID_SDK_ROOT}/build-tools/"* | sort -V | tail -n 1)"
fi

ZIPALIGN="${ZIPALIGN:-${BUILD_TOOLS_DIR:+${BUILD_TOOLS_DIR}/zipalign}}"
APKSIGNER="${APKSIGNER:-${BUILD_TOOLS_DIR:+${BUILD_TOOLS_DIR}/apksigner}}"
ZIPALIGN="${ZIPALIGN:-zipalign}"
APKSIGNER="${APKSIGNER:-apksigner}"

ALIGNED_APK="$(mktemp --suffix=.apk)"
trap 'rm -f "${ALIGNED_APK}"' EXIT

"${ZIPALIGN}" -p -f 4 "${UNSIGNED_APK}" "${ALIGNED_APK}"

mkdir -p "$(dirname "${SIGNED_APK}")"
"${APKSIGNER}" sign \
    --ks "${ANDROID_KEYSTORE_PATH}" \
    --ks-key-alias "${ANDROID_KEY_ALIAS}" \
    --ks-pass "env:ANDROID_KEYSTORE_PASSWORD" \
    --key-pass "env:ANDROID_KEY_PASSWORD" \
    --out "${SIGNED_APK}" \
    "${ALIGNED_APK}"

"${APKSIGNER}" verify --verbose --print-certs "${SIGNED_APK}"
echo "Signed Android Release APK ready: ${SIGNED_APK}"
