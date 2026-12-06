#!/usr/bin/env bash
set -euo pipefail

CONFIG_LOG="${1:?usage: verify-linux-configure.sh <configure.log> <qt_bin_dir>}"
QT_BIN_DIR="${2:?usage: verify-linux-configure.sh <configure.log> <qt_bin_dir>}"

EXPECTED_QT="6.12.1"
EXPECTED_MPV_PC="2.6.0"
EXPECTED_PLACEBO_PC="7.387.0"

echo "=== Verifying configure output (${CONFIG_LOG}) ==="
if ! grep -q "ui=ON" "${CONFIG_LOG}"; then
    echo "ERROR: configure guard failed: expected 'ui=ON' in ${CONFIG_LOG}" >&2
    exit 1
fi
if ! grep -q "mpv=ON" "${CONFIG_LOG}"; then
    echo "ERROR: configure guard failed: expected 'mpv=ON' in ${CONFIG_LOG}" >&2
    exit 1
fi
echo "OK: ui=ON and mpv=ON present in ${CONFIG_LOG}"

set -x
if [ -x "${QT_BIN_DIR}/qtpaths6" ]; then
    QT_VER="$("${QT_BIN_DIR}/qtpaths6" --qt-version)"
elif [ -x "${QT_BIN_DIR}/qmake6" ]; then
    QT_VER="$("${QT_BIN_DIR}/qmake6" -query QT_VERSION)"
else
    echo "ERROR: neither qtpaths6 nor qmake6 found in ${QT_BIN_DIR}" >&2
    exit 1
fi

MPV_PC="$(pkg-config --modversion mpv)"
PLACEBO_PC="$(pkg-config --modversion libplacebo)"
set +x

echo "Qt6 version check: expected ${EXPECTED_QT}, got ${QT_VER}"
if [ "${QT_VER}" != "${EXPECTED_QT}" ]; then
    echo "ERROR: Qt6 version mismatch: expected ${EXPECTED_QT}, got ${QT_VER}" >&2
    exit 1
fi

echo "libmpv pkg-config check: expected ${EXPECTED_MPV_PC}, got ${MPV_PC}"
if [ "${MPV_PC}" != "${EXPECTED_MPV_PC}" ]; then
    echo "ERROR: libmpv pkg-config mismatch: expected ${EXPECTED_MPV_PC}, got ${MPV_PC}" >&2
    exit 1
fi

echo "libplacebo pkg-config check: expected ${EXPECTED_PLACEBO_PC}, got ${PLACEBO_PC}"
if [ "${PLACEBO_PC}" != "${EXPECTED_PLACEBO_PC}" ]; then
    echo "ERROR: libplacebo pkg-config mismatch: expected ${EXPECTED_PLACEBO_PC}, got ${PLACEBO_PC}" >&2
    exit 1
fi

echo "All Linux configure & version guards PASSED."
