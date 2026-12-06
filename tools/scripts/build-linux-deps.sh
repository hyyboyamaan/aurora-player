#!/usr/bin/env bash
set -euo pipefail

PREFIX="${1:-${AURORA_DEPS_PREFIX:-$HOME/aurora-deps}}"
QT_VERSION="6.12.1"
AQT_VERSION="3.3.0"
LIBPLACEBO_TAG="v7.387.0"
LIBPLACEBO_COMMIT="275f7dea27924cdd34ab2e6c20e448b6bc4fab65"
MPV_TAG="v0.42.0"
MPV_COMMIT="b0841e8c4d156b8403dc1876c4cbd9011eb583f3"

STAMP_FILE="${PREFIX}/.aurora-deps-ok"
EXPECTED_STAMP="qt=${QT_VERSION};aqt=${AQT_VERSION};libplacebo=${LIBPLACEBO_TAG};mpv=${MPV_TAG}"

if [ -f "${STAMP_FILE}" ] && [ "$(cat "${STAMP_FILE}")" = "${EXPECTED_STAMP}" ]; then
    echo "INFO: Cached Linux dependencies match (${EXPECTED_STAMP}); skipping rebuild."
    exit 0
fi

echo "=== STEP 1: Pre-check required build tools and system libraries ==="
missing=()
for cmd in cmake ninja meson pkg-config git python3 gcc g++ ffmpeg; do
    if ! command -v "${cmd}" >/dev/null 2>&1; then
        missing+=("tool:${cmd}")
    fi
done
for pc in libavcodec libavfilter libavformat libavutil libswresample libswscale libass vulkan gl egl zlib; do
    if ! pkg-config --exists "${pc}" 2>/dev/null; then
        missing+=("pkg-config:${pc}")
    fi
done
if [ ! -f /usr/include/glslang/build_info.h ]; then
    missing+=("header:/usr/include/glslang/build_info.h")
fi
if [ "${#missing[@]}" -gt 0 ]; then
    echo "ERROR: Missing required Linux build dependencies: ${missing[*]}" >&2
    exit 1
fi
echo "Pre-check OK (meson=$(meson --version), libavcodec=$(pkg-config --modversion libavcodec), libass=$(pkg-config --modversion libass), vulkan=$(pkg-config --modversion vulkan))."

set -x
echo "=== STEP 2: Prepare prefix ${PREFIX} ==="
rm -rf "${PREFIX}"
mkdir -p "${PREFIX}/qt" "${PREFIX}/mpv"

BUILD_TMP="$(mktemp -d)"
trap 'rm -rf "${BUILD_TMP}"' EXIT

echo "=== STEP 3: Install pinned Qt ${QT_VERSION} via aqtinstall==${AQT_VERSION} ==="
python3 -m venv "${BUILD_TMP}/aqt-venv"
"${BUILD_TMP}/aqt-venv/bin/pip" install --no-cache-dir "aqtinstall==${AQT_VERSION}"
"${BUILD_TMP}/aqt-venv/bin/aqt" install-qt linux desktop "${QT_VERSION}" linux_gcc_64 \
    -m qtshadertools -O "${PREFIX}/qt"

echo "=== STEP 4: Clone and build pinned libplacebo ${LIBPLACEBO_TAG} (commit ${LIBPLACEBO_COMMIT}) ==="
git clone --depth 1 --branch "${LIBPLACEBO_TAG}" \
    https://github.com/haasn/libplacebo.git "${BUILD_TMP}/libplacebo"
ACTUAL_PLACEBO_COMMIT="$(git -C "${BUILD_TMP}/libplacebo" rev-list -n 1 "${LIBPLACEBO_TAG}")"
test "${ACTUAL_PLACEBO_COMMIT}" = "${LIBPLACEBO_COMMIT}"
git -C "${BUILD_TMP}/libplacebo" submodule update --init --recursive --depth 1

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

echo "=== STEP 5: Clone and build pinned libmpv ${MPV_TAG} (commit ${MPV_COMMIT}) ==="
git clone --depth 1 --branch "${MPV_TAG}" \
    https://github.com/mpv-player/mpv.git "${BUILD_TMP}/mpv"
ACTUAL_MPV_COMMIT="$(git -C "${BUILD_TMP}/mpv" rev-list -n 1 "${MPV_TAG}")"
test "${ACTUAL_MPV_COMMIT}" = "${MPV_COMMIT}"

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

echo "=== STEP 6: Verify installed pkg-config versions ==="
PKG_CONFIG_PATH="${PREFIX}/mpv/lib/pkgconfig" pkg-config --modversion libplacebo
PKG_CONFIG_PATH="${PREFIX}/mpv/lib/pkgconfig" pkg-config --modversion mpv

printf '%s\n' "${EXPECTED_STAMP}" > "${STAMP_FILE}"
set +x
echo "INFO: Built Linux dependencies successfully: ${EXPECTED_STAMP}"
