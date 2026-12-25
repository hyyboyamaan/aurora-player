# Android Shell Smoke Checklist (Slice 062)

- **Status**: `BLOCKED` on-device (no physical ARM64 Android device attached during Slice 062 execution; `adb devices -l` empty).
- **Local Debug APK**: Built (`build/android-arm64-debug/apps/android/android-build/build/outputs/apk/debug/android-build-debug.apk`).

## Operator On-Device Checklist

1. Connect an ARM64 Android device (API 26+) with USB debugging enabled and verify `adb devices -l`.
2. Install the debug APK:
   `adb install -r build/android-arm64-debug/apps/android/android-build/build/outputs/apk/debug/android-build-debug.apk`
3. Launch the app and capture logcat:
   `adb logcat -c && adb shell am start -n org.example.aurora/org.qtproject.qt.android.bindings.QtActivity`
   `adb logcat -d -s Qt AuroraPlayer AndroidRuntime`
4. Verify:
   - [ ] App launches to `Main.qml` without `FATAL` or `AndroidRuntime` crash.
   - [ ] Core UI renders cleanly at device DPI.
   - [ ] Logcat excerpt + screenshot attached before marking on-device launch MET.
