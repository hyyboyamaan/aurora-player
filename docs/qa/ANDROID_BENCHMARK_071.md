# Android Benchmark Report (Slice 071)

- **Date**: `2026-12-25`
- **Device**: Samsung `SM-E156B` (`m15x`, `arm64-v8a`, Android 16 / API 36, build `BP4A.251205.006.E156BXXSCDZJ5`)
- **Build**: `android-arm64-debug` (`android-build-debug.apk`, unstripped debug Qt 6.6.3 QML shell without `libmpv.so`)

## Measured Results

| Metric | Value | Notes |
|---|---|---|
| **Debug APK Size (`arm64-v8a`)** | `20,810,282` bytes (`19.85 MB`) | Single-ABI `arm64-v8a` debug APK |
| **Cold Start (`TotalTime` / `WaitTime`)** | `1785 ms` / `1808 ms` | `am start -W` cold launch |
| **Initial Memory (`TOTAL PSS`)** | `254,391 KB` (`~248 MB`) | `Native Heap 48,044 KB`, `Dalvik Heap 5,096 KB`, `EGL mtrack 75,529 KB`, `GL mtrack 54,592 KB` |
| **Post-Stress Memory (`TOTAL PSS`)** | `536,182 KB` (`~523 MB`) | After 15 BG/FG + 16 rotation cycles; PID `29006` survived with 0 `AndroidRuntime:E` / `Qt:E` errors |
| **1080p H.264 / 4K HEVC/AV1 MediaCodec vs SW** | `BLOCKED` | Requires `libmpv.so` + `FFmpeg` Android cross-compile (`tools/scripts/build-android-deps.sh`) |

## Prioritized Perf Issues Filed (No Speculative Optimization Here)

1. **P1 — EGL/GL PSS Growth Across Rotation/BG-FG Cycles**: `TOTAL PSS` rose from `254 MB` to `536 MB` across 15 BG/FG + 16 rotation cycles. Investigate Qt Quick scenegraph/GL resource release on `onStop` / rotation in Slice 138+.
2. **P2 — Release APK Size & Symbol Stripping**: Measure stripped Release APK + `R8` shrinking once `libmpv.so` is bundled.
