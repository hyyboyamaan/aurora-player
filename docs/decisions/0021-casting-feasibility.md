# ADR-0021: Casting Feasibility Spike & Decision (`Slice 115`)

- **Status**: Accepted — **DEFER** casting implementation
- **Date**: `2026-12-30`

## Context

Evaluated casting targets (`Chromecast / Google Cast`, `AirPlay`, `DLNA Renderer Push`, `Miracast`) to decide whether to ship a casting feature in MVP/Phase 8 or defer.

## Target Comparison

| Target | SDK / Licensing | Platforms | Codec / Transcoding Needs | Legal / DRM / Privacy |
| --- | --- | --- | --- | --- |
| **Chromecast / Google Cast** | Google Cast SDK (proprietary Android/iOS; undocumented/reverse-engineered on desktop) | Android/iOS official; Desktop requires reverse-engineered TLS/Protobuf | Receiver limited to H.264/VP9/AAC/Opus; MKV/HEVC/ASS requires local HTTP + live remux/transcode | Proprietary receiver app ID; mDNS discovery; cloud receiver fetch |
| **AirPlay** | Apple proprietary (`AVRoutePickerView` on Apple platforms only) | macOS/iOS only | Requires MP4/HLS/FairPlay; no cross-platform SDK | Proprietary protocol on Windows/Linux/Android |
| **DLNA Renderer Push** | Open UPnP AVTransport SOAP over HTTP | Cross-platform (Windows/macOS/Linux/Android) | Renderer codec support varies wildly; external SRT/ASS unreliable | LAN-only (no cloud); requires local HTTP media server |
| **Miracast** | OS display mirroring | Windows/Android OS-level | OS handles display mirroring | Not a media-casting API; high battery/latency |

## UX & Engineering Limitations

- **Sender vs Receiver Playback**: Switching from local `libmpv` playback to a remote receiver breaks frame-accurate A-B loop, ASS subtitle styling, equalizer/ReplayGain DSP, and chapter/bookmark sync.
- **Transcoding Cost**: Supporting MKV/ASS/FLAC/AV1 on Chromecast/DLNA requires bundling and supervising an active local HTTP server + FFmpeg transcode/remux pipeline (significant CPU, battery, and attack-surface cost).
- **Maintenance Estimate**: ~6–10 person-weeks across desktop + Android plus ongoing receiver/transcoding maintenance.

## Decision: **DEFER**

Do **not** ship casting in Phase 8. Keep all release targets free of casting prototypes and third-party Cast SDKs.

## Revisit Triggers

Re-evaluate only after:
1. Core desktop & Android `1.0` releases are stable, AND
2. A local HTTP streaming/remux server is justified and threat-modeled as its own dedicated phase.
