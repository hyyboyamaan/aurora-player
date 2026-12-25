# ADR-0013: Android ABI Packaging Policy (Placeholder)

- **Status**: Proposed (decision deferred to Slice 071)
- **Date**: 2026-12-24
- **Related Slices**: 062, 071

## Context

Slice 062 establishes `arm64-v8a` as the primary Android target ABI and `x86_64` for emulator CI. Whether to ship 32-bit `armeabi-v7a` or `x86` APKs/AAB splits depends on measured binary size, `libmpv` + `FFmpeg` footprint, and device telemetry-free compatibility needs.

## Decision (Deferred)

- **Now (Slice 062)**: Support `arm64-v8a` first and `x86_64` for emulator CI.
- **Slice 071**: Measure APK/AAB sizes and benchmark 1080p/4K playback before deciding whether `armeabi-v7a` is included or excluded.
