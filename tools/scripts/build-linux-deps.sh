#!/usr/bin/env bash
set -euo pipefail

PREFIX="${1:-${AURORA_DEPS_PREFIX:-$HOME/aurora-deps}}"
QT_VERSION="6.12.1"
AQT_VERSION="3.3.0"
LIBPLACEBO_TAG="v7.387.0"
MPV_TAG="v0.42.0"

STAMP_FILE="${PREFIX}/.aurora-deps-ok"
EXPECTED_STAMP="qt=${QT_VERSION};aqt=${AQT_VERSION};libplacebo=${LIBPLACEBO_TAG};mpv=${MPV_TAG}"

if [ -f "${STAMP_FILE}" ] && [ "$(cat "${STAMP_FILE}")" = "${EXPECTED_STAMP}" ]; then
    echo "INFO: Cached Linux dependencies match (${EXPECTED_STAMP}); skipping rebuild."
    exit 0
fi

echo "INFO: Building Linux dependencies into ${PREFIX} (${EXPECTED_STAMP})..."
rm -rf "${PREFIX}"
mkdir -p "${PREFIX}/qt" "${PREFIX}/mpv"

BUILD_TMP="$(mktemp -d)"
trap 'rm -rf "${BUILD_TMP}"' EXIT

# 1. Install pinned Qt 6.12.1 via pinned aqtinstall
python3 -m venv "${BUILD_TMP}/aqt-venv"
"${BUILD_TMP}/aqt-venv/bin/pip" install --no-cache-dir "aqtinstall==${AQT_VERSION}"
"${BUILD_TMP}/aqt-venv/bin/aqt" install-qt linux desktop "${QT_VERSION}" linux_gcc_64 \
    -m qtshadertools -O "${PREFIX}/qt"

# 2. Build pinned libplacebo (v7.387.0, >=7.387.0 required by mpv v0.42.0)
git clone --depth 1 --branch "${LIBPLACEBO_TAG}" \
    https://github.com/haasn/libplacebo.git "${BUILD_TMP}/libplacebo"
meson setup "${BUILD_TMP}/libplacebo-build" "${BUILD_TMP}/libplacebo" \
    --prefix="${PREFIX}/mpv" \
    --libdir=lib \
    --buildtype=release \
    -Dvulkan=enabled \
    -Dglslang=enabled \
    -Ddemos=false \
    -Dtests=false
meson compile -C "${BUILD_TMP}/libplacebo-build"
meson install -C "${BUILD_TMP}/libplacebo-build"

# 3. Build pinned libmpv (v0.42.0) against our libplacebo prefix
git clone --depth 1 --branch "${MPV_TAG}" \
    https://github.com/mpv-player/mpv.git "${BUILD_TMP}/mpv"
PKG_CONFIG_PATH="${PREFIX}/mpv/lib/pkgconfig:${PKG_CONFIG_PATH:-}" \
meson setup "${BUILD_TMP}/mpv-build" "${BUILD_TMP}/mpv" \
    --prefix="${PREFIX}/mpv" \
    --libdir=lib \
    --buildtype=release \
    -Dlibmpv=true \
    -Dcplayer=false \
    -Dtests=false \
    -Dmanpage-build=disabled \
    -Dhtml-build=disabled \
    -Dpdf-build=disabled
meson compile -C "${BUILD_TMP}/mpv-build"
meson install -C "${BUILD_TMP}/mpv-build"

printf '%s\n' "${EXPECTED_STAMP}" > "${STAMP_FILE}"
echo "INFO: Built Linux dependencies successfully: ${EXPECTED_STAMP}"
