# ADR-0013: Android ABI Packaging Policy

- **Status**: Accepted (based on Slice 071 `SM-E156B` baseline; re-evaluate only if 32-bit device demand arises)
- **Date**: 2026-12-25
- **Related Slices**: 062, 071

## Context

Slice 062 established `arm64-v8a` as the primary ABI and `x86_64` for emulator CI. On a physical `arm64-v8a` device (`SM-E156B`, Android 16 / API 36), the `arm64-v8a` Qt 6.6.3 debug APK alone is `19.85 MB` (`20,810,282` bytes) before bundling `libmpv.so` + `FFmpeg` (which adds ~10–18 MB per ABI).

## Decision

1. **Ship `arm64-v8a` as the primary release ABI** (required by Google Play and all modern Android devices).
2. **Keep `x86_64` for emulator CI only** (`android-x86_64-debug` preset), not for end-user distribution.
3. **Exclude 32-bit `armeabi-v7a` and `x86`**: Bundling `armeabi-v7a` doubles native Qt + `libmpv` + `FFmpeg` size (~+25–35 MB) for legacy `< 2019` 32-bit-only hardware, while our `minSdk = 26` floor already targets modern devices.

## Consequences

- Smaller APKs/AABs, simpler `build-android-deps.sh` CI matrix (`arm64-v8a` only), and no 32-bit FFmpeg/NEON maintenance burden.
