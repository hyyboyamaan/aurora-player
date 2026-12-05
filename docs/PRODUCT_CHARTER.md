# Aurora Player (Provisional Codename) — Product Charter

> **Status**: Draft (Slice 001) · **Codename**: Aurora Player (provisional; naming rules in Slice 002; license selection in Slice 003)

## 1. Vision

Aurora Player (provisional codename) is an open-source, ad-free, telemetry-free, offline-first cross-platform media player designed for fast, reliable local audio and video playback. Built on a strict layered architecture (Qt 6 / Qt Quick UI, C++20 application and domain logic, an isolated `libmpv` playback adapter, and local SQLite persistence), it prioritizes predictable performance, clean ergonomics, and user privacy over cloud lock-in or feature bloat.

## 2. Target Users

| Persona | Primary Needs | Key Frustrations Solved |
|---|---|---|
| **Everyday Desktop Viewer** | Instant launch, crisp video/audio, remembered playback position, simple keyboard/mouse controls. | Cluttered interfaces, sluggish startup, broken resume state. |
| **Anime & Subtitled-Media Enthusiast** | Accurate ASS/SSA/SRT subtitle rendering, multi-track audio/subtitle switching, frame-accurate seeking, chapter navigation. | Dropped subtitle styling, audio/subtitle desync, slow seeking on large MKV files. |
| **Offline-First & Privacy-Conscious User** | Zero telemetry, zero ads, no account prompts, deterministic local-only operation. | Background network calls, forced sign-ins, opaque data collection. |
| **Audio & Local-Library Listener** | Gapless/clean local playback, playlists, queue management, lightweight resource footprint. | Heavy browser-based players consuming excessive RAM for simple local files. |

## 3. Principles

1. **Offline-First & Local-First**: Core playback, playlists, history, and preferences work 100% offline with zero network dependency.
2. **Privacy & Zero Telemetry by Default**: No ads, no analytics, no phone-home checks, and no logging of raw user file paths, URLs, or credentials.
3. **Strict Architectural Boundaries**: UI and domain layers never depend on `libmpv` headers or APIs; all decoder/renderer coupling stays isolated behind `PlaybackEngine`.
4. **Performance & Responsiveness**: Fast cold launch, low-latency seeking, and hardware-accelerated decoding where supported by the host platform.
5. **Format & Subtitle Fidelity**: Broad container, codec, and styled-subtitle support (via `libmpv`) without requiring external codec packs.
6. **Calm, Predictable UX**: Clean Qt Quick (QML) controls that stay out of the way of the media while remaining keyboard- and mouse-accessible.
7. **Testability & Determinism**: Domain and application logic compile and test headlessly without requiring a live GUI or media hardware.
8. **Evidence-Based Claims Only**: No unsupported superiority claims over VLC or any other player; any competitor comparison must cite published, reproducible benchmarks.

## 4. MVP vs. Post-MVP

| Capability Area | MVP | Post-MVP |
|---|---|---|
| **Playback Core** | Local video/audio playback via `libmpv`, play/pause, seek, volume/mute, playback speed, hardware decoding toggle. | A-B loop, frame-by-frame stepping presets, advanced shader/upscaling profiles. |
| **Tracks & Subtitles** | Embedded & external subtitle loading (SRT/ASS/VTT), audio/subtitle track switching, basic subtitle delay/scale. | Online subtitle search (opt-in), dual-subtitle display, custom style overrides. |
| **Queue & Playlists** | Single-window file open, drag-and-drop, basic local queue/playlist, M3U/M3U8 import. | Smart/filtered playlists, folder watch/library indexing, rich metadata/artwork scraping. |
| **Persistence** | Local SQLite storage for preferences, recent files (opt-out/clearable), and resume-playback positions. | Encrypted/portable profile export, cross-device sync (opt-in only). |
| **UI & Ergonomics** | Qt 6 / QML player window, OSD transport bar, fullscreen/windowed modes, core keyboard shortcuts. | Mini-player / picture-in-picture, customizable keybindings, theme editor. |
| **Platform Integration** | Native file dialogs, OS media-key hooks, sleep/screensaver inhibit during playback. | System-tray mode, shell context-menu integration, Casting/DLNA, mobile/Android UI. |
| **Network & Extensibility** | Direct user-provided HTTP/HTTPS stream URLs (opt-in, no background discovery). | Plugin/extension sandbox, remote control companion, isolated Rust helper services if needed. |

## 5. Non-Goals

- **No advertisements, sponsorships, or promotional nags** in any build.
- **No mandatory user accounts** or identity walls.
- **No mandatory cloud services** or remote state required for local playback.
- **No AI/ML features as a playback dependency** (local playback must never require models or inference).
- **No DRM circumvention** or bypassing of content-protection mechanisms.
- **No unverified superiority claims** over VLC, mpv, IINA, or other media players.

## 6. Platform Targets

| Platform | Minimum OS Version (Placeholder) | Validation Slice |
|---|---|---|
| **Windows** | Windows 10 (version 21H2 / 64-bit) — *placeholder* | To be validated in **Slice 062** |
| **macOS** | macOS 13 Ventura (Apple Silicon & Intel) — *placeholder* | To be validated in **Slice 073** |
| **Linux** | Ubuntu 22.04 LTS / equivalent glibc + Wayland/X11 — *placeholder* | To be validated in **Slice 075** |
| **Android** | Android 11 (API level 30) — *placeholder* | To be validated in **Slice 077** |

## 7. Success Metrics

*All numeric targets below are **provisional** and subject to revision once baseline benchmarks are collected.*

| Metric | Provisional Target | Measurement Method |
|---|---|---|
| **Cold-launch time** | ≤ 800 ms (desktop, warm filesystem cache) *(provisional)* | Automated startup harness measuring process start to QML `Window` first-frame rendered event (`QElapsedTimer` / CI benchmark). |
| **Seek latency** | ≤ 150 ms (local 1080p H.264/HEVC keyframe-adjacent seek) *(provisional)* | Playback benchmark harness measuring `PlaybackEngine::seek()` call to `libmpv` playback-restart / frame-ready callback. |
| **Crash-free sessions** | ≥ 99.5% *(provisional)* | Local opt-in crash-report / QA test-matrix run ratio across automated soak and release-candidate test suites (zero silent telemetry). |
| **Compatibility-report pass rate** | ≥ 95% on curated format/subtitle matrix *(provisional)* | Automated integration suite verifying playback, audio/subtitle track enumeration, and clean teardown across reference container/codec profiles. |
