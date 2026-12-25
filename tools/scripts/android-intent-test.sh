#!/usr/bin/env bash
# Slice 072: adb intent test script (valid VIEW + malformed intent rejection).
set -euo pipefail

PKG="org.example.aurora"
ACT="${PKG}/${PKG}.AuroraActivity"

adb get-state >/dev/null
adb logcat -c

echo "1) Testing ACTION_VIEW with content:// URI..."
adb shell am start -n "${ACT}" -a android.intent.action.VIEW -d "content://media/external/video/media/1" -t "video/mp4"

echo "2) Testing malformed intent rejection (unsupported scheme)..."
adb shell am start -n "${ACT}" -a android.intent.action.VIEW -d "javascript:alert(1)" || true

sleep 2
echo "3) Checking logcat for crashes..."
adb logcat -d -s AndroidRuntime:E Qt:E AuroraActivity:I | tail -n 30
