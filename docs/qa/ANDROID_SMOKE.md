# Android Shell Smoke Checklist (Slice 062)

- **Status**: `MET` on physical ARM64 device (`SM-E156B`, Android 16 / API 36, `arm64-v8a`, build `BP4A.251205.006.E156BXXSCDZJ5`) on `2026-12-25`.
- **Debug APK**: `build/android-arm64-debug/apps/android/android-build/build/outputs/apk/debug/android-build-debug.apk` (`20,810,282` bytes / `19.85 MB`).

## Verified Evidence (`adb`, `2026-12-25`)

- `adb install -r ...android-build-debug.apk` → `Performing Streamed Install` → `Success`
- `adb shell am start -W -n org.example.aurora/org.example.aurora.AuroraActivity` → `Status: ok`, `LaunchState: COLD`, `TotalTime: 1785 ms`, `WaitTime: 1808 ms`
- `adb logcat`: `I Qt : qt started`; zero `AndroidRuntime:E` or `Qt:E` errors.
- [x] App launches to `Main.qml` without `FATAL` or `AndroidRuntime` crash.
- [ ] Visual screenshot inspection (optional manual capture).
