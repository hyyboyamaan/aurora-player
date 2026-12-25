#!/usr/bin/env bash
# Slice 071: Android cold-start, PSS memory, APK size, and stress benchmark runner.
set -euo pipefail

PKG="${1:-org.example.aurora}"
ACT="${PKG}/${PKG}.AuroraActivity"
APK="${2:-build/android-arm64-debug/apps/android/android-build/build/outputs/apk/debug/android-build-debug.apk}"

adb get-state >/dev/null
echo "=== Device ==="
adb shell getprop ro.product.model
adb shell getprop ro.build.version.release
adb shell getprop ro.build.version.sdk
adb shell getprop ro.product.cpu.abi

if [[ -f "${APK}" ]]; then
    echo "=== APK Size (bytes) ==="
    wc -c "${APK}"
fi

echo "=== Cold Start ==="
adb logcat -c
adb shell am force-stop "${PKG}"
adb shell am start -W -n "${ACT}"
sleep 3

echo "=== Memory (PSS) ==="
adb shell dumpsys meminfo "${PKG}" | grep -E "TOTAL PSS|Native Heap|Dalvik Heap|EGL mtrack|GL mtrack" || true
