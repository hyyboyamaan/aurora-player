#!/usr/bin/env bash
# Android background/foreground and rotation stress script (Slice 069).
set -euo pipefail

PKG="${1:-org.example.aurora}"
ACT="${PKG}/${PKG}.AuroraActivity"
BG_CYCLES="${BG_CYCLES:-200}"
ROT_CYCLES="${ROT_CYCLES:-100}"

adb get-state >/dev/null
adb logcat -c
adb shell am start -n "${ACT}"

echo "Running ${BG_CYCLES} background/foreground cycles..."
for i in $(seq 1 "${BG_CYCLES}"); do
    adb shell input keyevent KEYCODE_HOME
    adb shell am start -n "${ACT}" >/dev/null
done

echo "Running ${ROT_CYCLES} rotation cycles..."
adb shell settings put system accelerometer_rotation 0
for i in $(seq 1 "${ROT_CYCLES}"); do
    ROT=$((i % 4))
    adb shell settings put system user_rotation "${ROT}"
done
adb shell settings put system accelerometer_rotation 1

echo "Checking logcat for FATAL / ANR..."
adb logcat -d -s AndroidRuntime:E ActivityManager:E Qt:W | tail -n 50
