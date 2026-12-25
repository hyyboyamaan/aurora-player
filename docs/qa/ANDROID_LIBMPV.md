# Android `libmpv` + MediaCodec Verification Checklist (Slice 063)

- **Status**: `BLOCKED` (no physical ARM64 Android device attached; Android `libmpv.so` cross-compile pending on-device run).

## On-Device Verification Matrix

| Check | Codec / Fixture | Expected | Result | Notes |
|---|---|---|---|---|
| Hardware decode (`mediacodec-copy`) | `h264_aac.mp4` | Smooth A/V, no GL/EGL errors | `BLOCKED` | Needs physical ARM64 device + logcat |
| Hardware decode (`hevc`) | `hevc.mkv` | Plays with `MediaCodec` | `BLOCKED` | Needs physical ARM64 device + logcat |
| Software fallback (`av1`) | `av1.mkv` | Plays or reports honest codec error | `BLOCKED` | Needs physical ARM64 device + logcat |
| Engine contract suite | `EngineContractTests` | All contract assertions pass on-device | `BLOCKED` | Needs `adb` instrumented run |
