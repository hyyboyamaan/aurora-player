# ADR-0012: Android Playback Backend (`libmpv` + MediaCodec vs. Media3 Fallback)

- **Status**: Proposed (Go/No-Go pending physical ARM64 device verification)
- **Date**: 2026-12-24
- **Related Slices**: 063, 069

## Context

Aurora Player isolates all playback behind `IPlaybackEngine` (`src/playback/interface/`). On desktop, `MpvEngine` (`src/playback/mpv/`) uses `libmpv` `0.42.0` + `FFmpeg` with `vo=libmpv` over OpenGL. On Android (`arm64-v8a`, minSdk 26), we must choose a playback engine path that supports hardware decoding (`MediaCodec`), wide format coverage, and clean integration with Qt Quick OpenGL/EGL (`VideoSurface`).

## Decision

1. **Primary Path (`libmpv` + `FFmpeg` with `MediaCodec`)**:
   - Cross-compile `FFmpeg` (`--enable-mediacodec --enable-jni`) and `libmpv` `v0.42.0` (`-Dlibmpv=true -Dcplayer=false`) via `tools/scripts/build-android-deps.sh` using NDK `27.2.12479018`.
   - Render via `vo=libmpv` over Android EGL (`QQuickFramebufferObject`) with `hwdec=mediacodec-copy` first (and `mediacodec` zero-copy evaluated on-device in Slice 069), audio via `ao=audiotrack,opensles,null`.
   - Keeps `Aurora::mpv` isolation identical to desktop.
2. **Fallback Path (`Media3 / ExoPlayer` behind `IPlaybackEngine`)**:
   - If on-device testing reveals unworkable `MediaCodec` surface/EGL instability or binary-size/GPL constraints, implement a `Media3Engine` adapter in `src/playback/media3/` behind `IPlaybackEngine` without altering `src/domain/` or `src/app/`.

## Consequences

- **Go/No-Go Gate**: On-device MediaCodec playback and contract tests remain `BLOCKED` (`docs/qa/ANDROID_LIBMPV.md`) until tested on a physical ARM64 Android device.
