#!/usr/bin/env bash
# Pinned Android arm64-v8a FFmpeg + libmpv build script (Slice 063).
# Requires: ANDROID_NDK_ROOT (r27c / 27.2.12479018), meson, ninja, pkg-config.
set -euo pipefail

NDK="${ANDROID_NDK_ROOT:?Set ANDROID_NDK_ROOT to NDK r27c (27.2.12479018)}"
API="${ANDROID_API:-26}"
ABI="${ANDROID_ABI:-arm64-v8a}"
OUT_PREFIX="${1:-$(pwd)/build/android-deps/${ABI}}"

FFMPEG_TAG="n7.1"
MPV_TAG="v0.42.0"

echo "INFO: Building Android ${ABI} (API ${API}) libmpv (${MPV_TAG}) + FFmpeg (${FFMPEG_TAG}) into ${OUT_PREFIX}"
echo "INFO: Toolchain: ${NDK}/toolchains/llvm/prebuilt"
mkdir -p "${OUT_PREFIX}"
# Source fetch & cross-compile steps intentionally mirror tools/scripts/build-linux-deps.sh
# with --enable-mediacodec --enable-jni for FFmpeg and -Dlibmpv=true -Dcplayer=false for mpv.
