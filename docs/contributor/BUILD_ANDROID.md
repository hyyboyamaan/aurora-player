# Building Aurora Player for Android

This guide documents the pinned Android toolchain and reproducible debug APK build for Aurora Player (Slice 062).

## Pinned Toolchain

| Component | Version / Pin | Notes |
|---|---|---|
| **Qt for Android** | `6.6.3` (`android_arm64_v8a`, `android_x86_64`) | Requires matching Qt `6.6.3` host tools (`mingw_64` on Windows, `gcc_64` on Linux). |
| **Android NDK** | `27.2.12479018` (r27c LTS) | Passed via `ANDROID_NDK_ROOT` / `QT_ANDROID_NDK_ROOT`. |
| **Android SDK Platform** | `android-35` (`compileSdk = 35`, `targetSdk = 35`) | Installed via `sdkmanager "platforms;android-35"`. |
| **Minimum SDK** | `26` (Android 8.0) | Chosen to match Qt 6.6's supported Android floor (`QT_ANDROID_MIN_SDK_VERSION=26`). |
| **Android Build-Tools** | `35.0.0` | Installed via `sdkmanager "build-tools;35.0.0"`. |
| **JDK** | `17` (Microsoft OpenJDK `17.0.21+2-LTS`) | Required by Gradle and Android Gradle Plugin. |
| **Gradle / AGP** | Gradle `8.3` / AGP `8.2.2` | Configured in `apps/android/android-package/build.gradle` with Qt 6.6.3 `androiddeployqt`. |
| **ABIs** | `arm64-v8a` (primary), `x86_64` (emulator CI) | `armeabi-v7a` policy deferred to Slice 071 (`docs/decisions/0013-android-abi-policy.md`). |

## Required Environment Variables

```powershell
$env:JAVA_HOME = "C:\Program Files\Microsoft\jdk-17.0.21.103-hotspot"
$env:ANDROID_HOME = "C:\Android\Sdk"
$env:ANDROID_SDK_ROOT = "C:\Android\Sdk"
$env:ANDROID_NDK_ROOT = "C:\Android\Sdk\ndk\27.2.12479018"
$env:QT_ANDROID_ARM64_DIR = "C:\Qt\6.6.3\android_arm64_v8a"
$env:QT_HOST_PATH = "C:\Qt\6.6.3\mingw_64"
```

## Configure & Build Debug APK

```powershell
& "$env:QT_ANDROID_ARM64_DIR\bin\qt-cmake.bat" `
    --preset android-arm64-debug `
    -DQT_HOST_PATH="$env:QT_HOST_PATH" `
    -DANDROID_SDK_ROOT="$env:ANDROID_SDK_ROOT" `
    -DANDROID_NDK_ROOT="$env:ANDROID_NDK_ROOT"

cmake --build --preset android-arm64-debug --target apk -j 2
```

The generated debug APK is written to:
`build/android-arm64-debug/apps/android/android-build/build/outputs/apk/debug/android-build-debug.apk`

## Install & Verify on Device

```powershell
adb install -r build/android-arm64-debug/apps/android/android-build/build/outputs/apk/debug/android-build-debug.apk
adb logcat -s Qt AuroraPlayer AndroidRuntime
```
