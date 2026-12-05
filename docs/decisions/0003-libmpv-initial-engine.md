# ADR-0003: libmpv as Initial Engine Behind PlaybackEngine

- **Status**: `accepted` *(desktop MVP)* · **`proposed` for Android** *(to be validated in Slice 077)*
- **Date**: `2026-12-05`

## Context

Aurora Player *(provisional codename)* needs broad container/codec support, accurate ASS/SSA/SRT subtitle rendering, hardware decoding, and gapless/low-latency seeking without writing a custom demuxer/decoder/renderer pipeline from scratch.

## Decision

Use **`libmpv`** as the initial playback backend, strictly isolated inside `src/playback/mpv/` behind the pure C++20 `PlaybackEngine` interface (`src/playback/`). **libmpv-on-Android remains `proposed`** until build size, hardware decode (`MediaCodec`), and surface-handoff behavior are validated in Slice 077.

## Alternatives Considered

1. **Raw FFmpeg (`libav*`) + Custom Renderer**:
   - *Pros*: Full control over decode pipeline, audio/video sync, and LGPL-only build configuration.
   - *Cons*: Enormous engineering effort to match `libmpv`/`libass` subtitle fidelity, A/V sync, hardware-accel backends (D3D11VA/VideoToolbox/VA-API/Vulkan), and color management.
2. **GStreamer**:
   - *Pros*: Modular plugin pipeline, LGPL core, strong Linux integration.
   - *Cons*: Complex cross-platform packaging on Windows/macOS, heavier plugin-registry setup, and weaker out-of-the-box ASS/anime-subtitle parity compared to `libmpv` + `libass`.
3. **Qt Multimedia (`QMediaPlayer`)**:
   - *Pros*: Built into Qt 6 with native QML integration.
   - *Cons*: Delegates to OS backends (WMF/AVFoundation/GStreamer/FFmpeg) with inconsistent codec/subtitle support across platforms and limited fine-grained track/seek control.
4. **libVLC**:
   - *Pros*: Battle-tested cross-platform playback engine with wide format support.
   - *Cons*: Heavier plugin architecture, less direct GPU-render-API ergonomics inside custom Qt Quick scenes, and LGPL/GPL packaging tradeoffs still require audit.

## Consequences / Tradeoffs

- **Positive**: Immediate access to `libmpv` + `libass` + FFmpeg capabilities while keeping `src/ui/` and `src/domain/` decoupled via `PlaybackEngine`.
- **Negative**: Requires careful build-flag auditing (`--enable-lgpl` vs. GPL components in `docs/LICENSING.md`) and disciplined async event marshaling from `mpv_wait_event`.

## Revisit Triggers

- `libmpv` LGPL build configuration cannot satisfy target licensing constraints (before Slice 021).
- Seek latency fails to meet the **≤ 150 ms** provisional target on baseline 1080p hardware-decoded media, or `libmpv` on Android fails Slice 077 validation (e.g., > 25 MB per-ABI binary bloat or broken `MediaCodec` zero-copy).
