# CONTEXT.md — Permanent Project Knowledge & Architectural Context

## 1. Project Identity

- **Project Name**: Aurora Player *(provisional codename — see `docs/IDENTITY.md`; trademark/naming review required before public release)*
- **Reverse-Domain App ID**: `org.example.aurora` *(provisional, single-sourced via `AURORA_APP_ID` in `CMakeLists.txt`)*
- **Version**: `0.1.0` (from `VERSION`)
- **Repository**: `https://github.com/hyyboyamaan/aurora-player` (branch `main`)
- **Description**: Open-source, ad-free, telemetry-free, offline-first cross-platform media player built with Qt 6 / Qt Quick (QML), C++20, `libmpv`, and local SQLite persistence.
- **Primary Objectives**: Fast cold launch, low-latency seeking, accurate styled-subtitle rendering (ASS/SSA/SRT/VTT), clean keyboard- and mouse-accessible UX, and strict isolation of media-backend and platform code.
- **Intended Users**: Everyday desktop viewers, anime/subtitled-media enthusiasts, offline-first/privacy-conscious users, and local audio/library listeners (`docs/PRODUCT_CHARTER.md`).
- **Current Development Stage**: Early Alpha — Phase 0, Phase 1, and Phase 2 (`milestone/first-playable`) are complete; Phase 3 (Desktop Core UX) is in progress (`046`–`054` complete, `54/179` total slices done per `docs/agent/states.json`). Not packaged for end users yet.

## 2. Product Requirements

- **Core MVP Functionality**:
  - Local video and audio playback via `libmpv` (`vo=libmpv` OpenGL FBO in Qt Quick).
  - Play/pause, stop, relative/absolute seek, scrub bar with elapsed/total/remaining time, volume (`0..1.0` + optional soft-boost `1.5`), mute, speed (`0.25..4.0` + pitch correction).
  - Embedded and external subtitle loading (`.srt`, `.ass`, `.ssa`, `.vtt`, `.sub`), audio/subtitle/video track switching, audio/subtitle delay controls (`+/-60 s`).
  - Playback queue with `RepeatMode::Off | One | All`, seeded shuffle, natural EOF auto-advance, and M3U/M3U8 playlist models.
  - Responsive QML desktop UI: design tokens/themes (`light`, `dark`, `highContrast`, accent/density overrides), accessible component primitives, open file/folder dialogs, drag-and-drop, configurable keyboard shortcuts (`docs/user/SHORTCUTS.md`), fullscreen auto-hiding overlay, and HiDPI/multi-monitor window geometry persistence.
- **Supported Platforms**:
  - **Windows** (active development host: Windows 11, MSYS2 UCRT64; target min Windows 10 21H2, validation in Slice 062).
  - **Linux** (active CI host: Ubuntu 24.04; target min Ubuntu 22.04 LTS, validation in Slice 075).
  - **macOS** (target min macOS 13 Ventura, validation in Slice 073 — preset `ci-macos` exists, not yet validated).
  - **Android** (target min Android 11 API 30, validation in Slices 062–072 / 077 — `android-arm64-stub` preset exists, not yet implemented).
- **Non-Functional, Privacy & Security Requirements**:
  - **Offline-First & Zero Telemetry**: 100% functional offline; no ads, no analytics, no phone-home network calls (`AGENTS.md`, ADR-0010).
  - **No Sensitive Logging**: Never log raw user file paths, URLs, or credentials (`Redaction` / `SensitiveString` in `src/domain/logging/`).
  - **Provisional Performance Targets** (`docs/PRODUCT_CHARTER.md`): Cold launch `<= 800 ms`, seek latency `<= 150 ms`, crash-free sessions `>= 99.5%`, format compatibility pass rate `>= 95%` *(all provisional, unbenchmarked)*.
- **Explicitly Excluded Features (Non-Goals)**:
  - Advertisements, sponsorships, or promotional nags.
  - Mandatory user accounts or cloud services.
  - AI/ML features as a playback dependency.
  - DRM circumvention.
  - Unverified superiority claims over VLC or other players.

## 3. Technology Stack

| Technology | Verified Version / Pin | Purpose | Where Used | Compatibility Notes |
|---|---|---|---|---|
| **C++20** | GCC 16.2.0 (MSYS2 UCRT64), GCC 13+ (Ubuntu 24.04 CI) | Core domain, application, playback, and bridge logic | `src/`, `apps/`, `tests/` | `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion`; `AURORA_WARNINGS_AS_ERRORS=ON` in CI presets. |
| **Qt 6** | `6.12.1` (MSYS2 UCRT64 & Linux CI `build-linux-deps.sh`) | Desktop UI, QML scene graph, OpenGL FBO surface, SVG icons, Qt Test | `src/ui/`, `apps/desktop/`, `tests/ui/` | Modules: `Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`, `OpenGL`, `Svg`, `Test`, `QuickTest`. Windows forces `QSGRendererInterface::OpenGL`. |
| **libmpv** | `0.42.0` (`mpv-0.42.0-2` MSYS2; `v0.42.0` source build on Linux CI) | Media decoding, demuxing, audio/subtitle rendering, OpenGL render API | `src/playback/mpv/` **ONLY** | Note: `docs/LICENSING.md:47` still mentions `0.39.0` from early draft, superseded by `0.42.0` in CI/MSYS2/ADRs 0008. Linux CI build disables Lua. |
| **libplacebo** | `v7.387.0` (Linux CI) | GPU rendering dependency required by `libmpv` 0.42 | Linux CI deps (`tools/scripts/build-linux-deps.sh`) | Built from pinned source with submodules on Linux CI. |
| **FFmpeg** | `9.1-2` (MSYS2 UCRT64); Ubuntu 24.04 `libav*` + `ffmpeg` | Decoder backend for `libmpv` & synthetic test fixture generation | `tools/fixtures/generate.py`, `libmpv` | Synthetic fixtures only; never commit media sample files. |
| **CMake + Ninja** | CMake `>= 3.24`, Ninja | Build system and preset orchestration | `CMakeLists.txt`, `CMakePresets.json` | Presets: `dev-debug`, `dev-release`, `ci-linux`, `ci-windows`, `ci-macos`, `asan`, `tsan`, `android-arm64-stub`. |
| **Catch2** | `3.7.1` (`BSL-1.0`) | C++ unit, contract, and integration test framework | `tests/domain/`, `tests/app/`, `tests/playback/` | Test-only (`AURORA_BUILD_TESTS=ON`). |
| **SQLite** | *(pending persistence slice)* | Local preferences, playlists, history, resume positions | `src/persistence/` (currently placeholder) | Planned in ADR-0004; not yet integrated. Settings currently use crash-safe file store in `src/app/storage/`. |
| **Rust** | *(optional, disabled by default)* | Future isolated unsafe-parser/helper services | `AURORA_ENABLE_RUST=OFF` | Only when explicitly authorized by a slice (ADR-0005). |
| **Python 3** | System Python 3 + Jinja2 | Fixture generation, token generation, contrast/boundary/pin checks | `tools/scripts/`, `tools/fixtures/` | Required at configure time (`generate-tokens.py`). |
| **Tooling / Linters** | `clang-format-23` (`23.1.6`), `qmllint` (Qt 6.12.1), `actionlint v1.7.12` | Formatting, QML static analysis, workflow linting | `.github/workflows/ci.yml`, `tools/scripts/` | All pinned and verified in `policy-and-format` CI job. |

## 4. Architecture and System Design

Aurora Player enforces an 8-layer dependency-inversion architecture (`docs/architecture/OVERVIEW.md`, ADR-0009):

1. **UI / Presentation** (`src/ui/{bridge,qml}/`, `apps/desktop/`): Qt Quick QML views (`Main.qml`, `PlayerScreen.qml`, `LibraryScreen.qml`, `SettingsScreen.qml`, `components/Aurora*.qml`), `PlaybackViewModel`, `AppViewModel`, `ShortcutController`, `ErrorFeedbackController` / `ErrorFeedbackMapper`, `PreferencesViewModel`, `QueueListModel`, `Theme`, `VideoSurface` (`QQuickFramebufferObject`), `WindowGeometryManager`.
2. **Application** (`src/app/{composition,concurrency,include,playback,qt,storage}/`): `PlaybackService`, `SeekBarModel`, `AudioControlsModel`, `SubtitleLoader`, `ResumePolicy`, `M3uPlaylistCodec`, `ActionRegistry`, `CrashSafeSettingsStore`, `JsonRecentMediaStore`, `AppComposition`, `IDispatcher` / `ManualDispatcher`.
3. **Domain** (`src/domain/{errors,include,logging,media,playback,playlist,queue,settings}/`): Pure C++20 `Result<T>` / `Error`, `ILogger` + redaction, `MediaItem` / `MediaLocator`, `PlaybackState` machine, `PlaybackQueue`, `Playlist` serialization, `SettingsModel`. Zero Qt UI, `libmpv`, SQLite, or OS dependencies.
4. **Playback Interface** (`src/playback/interface/`): Pure C++20 `IPlaybackEngine` & `IVideoRenderer` interfaces, DTOs, and `EngineContractTests` (`MockEngine` in `tests/playback/`).
5. **libmpv Adapter** (`src/playback/mpv/`): `MpvEngine`, `MpvVideoRenderer`, `MpvEventPump`, `MpvEventMapper`, `MpvPropertyTable`. **Sole directory permitted to `#include <mpv/...>` or call `mpv_*` APIs.**
6. **Platform Adapters** (`src/platform/`): `QtFileOpener` (`IFileOpener` implementation); future native OS hooks.
7. **SQLite Persistence** (`src/persistence/`): Placeholder directory for future SQLite repositories.
8. **Isolated Services** *(future)*: Out-of-process Rust/plugin workers (not yet implemented).

**Key Data Flows**:
- **UI -> Playback**: QML -> `PlaybackViewModel` / `ShortcutController` -> `IPlaybackService` (`PlaybackService`) -> `IPlaybackEngine` (`MpvEngine`).
- **Playback -> UI**: `MpvEventPump` (dedicated thread) -> `MpvEventMapper` -> `PlaybackService` (plain `std::mutex`, outside-mutex listener dispatch via `EngineCallScope` guard) -> `PlaybackObserverBridge` -> `IDispatcher` -> `PlaybackViewModel` signals -> QML bindings.
- **Video Render**: `MpvEngine::videoRenderer()` -> `VideoSurface` (`QQuickFramebufferObject::Renderer` on Qt Quick render thread) -> physical-pixel OpenGL FBO (`logicalSize * effectiveDevicePixelRatio()`), `setMirrorVertically(false)`.

## 5. Repository Structure

```text
.
├── .github/workflows/ci.yml   # Linux CI (policy-and-format, build-and-test, ASan+UBSan, TSan)
├── apps/desktop/              # Desktop entry point (main.cpp) & Aurora.Ui QML module target
├── cmake/                     # CMake helpers (FindAuroraMpv, compiler warnings, presets support)
├── docs/
│   ├── agent/                 # Persistent project memory (CONTEXT, FAILED, HANDOFF, states, GENERAL)
│   ├── architecture/          # Layering, threading, rendering, QML bridge, tokens, state machine docs
│   ├── contributor/           # Build guides (Win/Linux/macOS), testing, logging, HANDOFF.md, QUICKSTART.md
│   ├── decisions/             # ADRs 0000..0011
│   ├── qa/                    # Manual QA matrices (DISPLAY_MATRIX.md)
│   ├── user/                  # Generated user docs (SHORTCUTS.md, DATA_LOCATIONS.md)
│   ├── AI_AGENT_SLICES.md     # Authoritative 179-slice execution blueprint (001-162 + 163-179)
│   ├── IDENTITY.md            # Provisional codename & rename checklist
│   ├── LICENSING.md           # License comparison & dependency audit (application license PENDING)
│   └── PRODUCT_CHARTER.md     # Vision, personas, MVP scope, non-goals
├── packaging/                 # Packaging placeholders
├── src/
│   ├── app/                   # Application services, composition, concurrency, storage, playback orchestration
│   ├── domain/                # Pure C++20 domain models, state machine, errors, redaction logger
│   ├── persistence/           # Placeholder for SQLite persistence
│   ├── platform/              # Platform adapters (QtFileOpener)
│   ├── playback/interface/    # Pure C++20 engine & renderer interfaces
│   ├── playback/mpv/          # Isolated libmpv adapter (sole mpv_* consumer)
│   └── ui/{bridge,qml}/       # C++ QML bridge ViewModels + QML screens & Aurora* components
├── tests/                     # Catch2 & QtTest suites (domain, playback, app, ui)
├── tools/
│   ├── fixtures/              # Synthetic FFmpeg fixture generator & manifest
│   └── scripts/               # Boundary check, qmllint, token lint, contrast check, format, pin checks
└── ui/                        # Design token/asset placeholders
```

## 6. Development Environment

**Windows (MSYS2 UCRT64)**:
```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
cmake --preset dev-debug
cmake --build --preset dev-debug -j 2
ctest --preset dev-debug --output-on-failure
```
*(Note: On this Windows host, `ninja`/`g++` can occasionally hit transient `CreateProcess` / `libuv` spawn limits at high parallelism; `-j 2` or `-j 1` resolves it.)*

**Linting, Boundaries & Policy Checks**:
```powershell
powershell -NoProfile -File tools/scripts/check_boundaries.ps1
powershell -NoProfile -File tools/scripts/lint.ps1 -QmlOnly -BuildDir build/dev-debug
python tools/scripts/lint-qml-tokens.py
python tools/scripts/check-contrast.py
powershell -NoProfile -File tools/scripts/format-check.ps1
python tools/scripts/check-pins.py
python tools/scripts/verify-action-pins.py
```

**Linux CI Presets**:
- `ci-linux` (Release + `-Werror`, `QT_QPA_PLATFORM=offscreen`, excludes `needs-hw` via `-LE needs-hw`).
- `asan` (`-fsanitize=address,undefined`, multiplier `3x` on integration wait budgets).
- `tsan` (`-fsanitize=thread`, multiplier `2x` on integration wait budgets, uses `.github` / repo TSan suppression files).

## 7. Engineering Rules and Constraints

- **Standing Rules (`AGENTS.md`)**:
  - One slice per task; strictly honor `NOT IN SCOPE`.
  - **NEVER** include `<mpv/...>` or call `mpv_*` APIs outside `src/playback/mpv/`.
  - **NEVER** add telemetry, analytics, ads, or network phone-home behavior.
  - **NEVER** log raw user file paths, URLs, or credentials.
  - **NEVER** commit signing keys, credentials, or media sample files.
  - **NEVER** execute shell commands built from user input.
  - Every new external dependency must be justified, version-pinned, and added to `docs/LICENSING.md` + `check-pins.py`.
  - QML rules: `Theme.*` tokens only (no raw hex/named colors, pixel font sizes, or non-zero spacing/radius literals), `pragma ComponentBehavior: Bound` where needed, `0` `qmllint` warnings.
  - Any test requiring a real GPU/windowed session must be labeled `needs-hw;interactive-session-only` so headless Linux CI skips it cleanly.
  - `docs/user/SHORTCUTS.md` is generated from `ActionRegistry` (`tools/` / `ui.shortcuts` verifies zero drift).

## 8. Important Decisions and Rationale

- **ADR-0001..0011** (`docs/decisions/`): Qt 6 / QML UI (desktop MVP), C++20 core, `libmpv` behind `PlaybackEngine`, SQLite local persistence, optional isolated Rust services (off by default), Catch2 v3 tests, vcpkg/pinned acquisition, strict layering & privacy.
- **Plain `std::mutex` + `EngineCallScope` (`594687d`)**: Replaced `std::recursive_mutex` in `PlaybackService`; callbacks from `IPlaybackEngine` must arrive asynchronously via `IDispatcher` and never re-entrantly inside an active `engine_.*` call.
- **`VideoSurface` `setMirrorVertically(false)` (`2e326ad`)**: Fixed inverted video rendering in Qt Quick `QQuickFramebufferObject`; guarded by `ecae419` asymmetric pixel orientation test.
- **Composable Subtitle Margin & Temporary `0..500` Clamp (`2b2ceaf`)**: `PlaybackService::setSubtitleMarginY` and `PlaybackViewModel` enforce a temporary `0..500` px clamp (`TODO(106)`), while `PlayerScreen.qml` composes `Math.max(userMarginPx, overlayClearance)` so Slice 106 can wire user subtitle bottom margin without losing overlay clearance.
- **Display Refresh Rate Hint (`acdc0fc`)**: `PlaybackService::setDisplayRefreshRateHz` forwards `QScreen::refreshRate()` to `display-fps-override`; under `vo=libmpv` embedded in Qt Quick, Qt Quick drives swapchain/vsync so this is a pacing hint only (`docs/qa/DISPLAY_MATRIX.md`).
- **ADR-0014..0018 (`docs/decisions/`)**: Windows installer via Inno Setup + `windeployqt` (`073`), macOS `universal2` / per-arch bundle policy (`075`), macOS App Sandbox + Security-Scoped Bookmarks (`076`), Linux Flatpak + AppImage + AppStream packaging (`077`), Pinned SQLite `3.55.0` amalgamation with FTS5 (`084`).
- **Single-Instance & CLI Boundary (`0320110`, `2d05184`)**: `CliParser` (`src/app/CliParser.cpp`) validates all CLI flags/schemes without invoking any shell; `SingleInstanceGuard` (`src/app/SingleInstanceGuard.cpp`) abstracts IPC over `ILocalIpcChannel` (`QtSingleInstanceChannel` uses `QLockFile` + `QLocalServer::UserAccessOption` + `<=64 KB` validated payloads).

## 9. Current Project State

- **Completed Phases**: Phase 0 (`001`–`012`), Phase 1 (`013`–`028`), Phase 2 (`029`–`045`, tagged `milestone/first-playable`), Phase 3 (`046`–`061`), Phase 4 (`062`–`072` host + physical `SM-E156B` shell/intent/benchmark verified; codec playback checks `BLOCKED` pending `libmpv.so`), Phase 5 (`073`–`083` Desktop platform integration complete), Phase 6 (`084`–`095` Media catalog & library complete), Phase 7 (`096`–`108` Advanced Playback & Subtitles complete), Phase 8 (`109`–`117` Network, subtitles, and advanced I/O complete).
- **Current Phase**: Phase 9 (Plugin system and extensibility — `118`+ pending).
- **Overall Progress**: `117 / 179` slices `done` (`65.4%`), `62` `pending`, `0` `in_progress`, `0` `blocked` (authoritative tracker: `docs/agent/states.json`).
- **Documentation Discrepancy Found**: `docs/AI_AGENT_SLICES.md:9` and its Phase Index table (`:31`) still say *"Slices 001–045 complete... Phase 3 not started"*, which is stale relative to `git log` (Phases 0–3 `001`–`061` are complete). `docs/contributor/HANDOFF.md` also stops at Slice 045 notes. `docs/agent/` is now the authoritative up-to-date operational tracker.

## 10. Known Risks and Constraints

- **Application License Pending**: `docs/LICENSING.md` marks the final application SPDX license as `PENDING` (counsel review needed because `libmpv`/`FFmpeg` GPL vs LGPL flags affect compatibility).
- **Rolling Local Windows Toolchain**: MSYS2 UCRT64 packages are rolling (`qt6-base 6.12.1`, `mpv 0.42.0-2`, `gcc 16.2.0`), unlike the pinned Linux CI dependency build (`tools/scripts/build-linux-deps.sh`).
- **Offscreen OpenGL Limitation**: `QT_QPA_PLATFORM=offscreen` on Windows lacks `opengl32sw.dll`, and Linux CI `offscreen` lacks a real GPU/display session. Four tests carry `needs-hw;interactive-session-only` (`ui.render_smoke`, `ui.render_stress`, `ui.e2e_smoke`, `ui.window_geometry` GL slot skipped offscreen).
- **Manual Hardware Checks Pending**: `docs/qa/DISPLAY_MATRIX.md` (100%/125%/150%/200%/mixed-DPI dual-monitor/sleep-wake) requires manual user execution on physical displays; real GPU-reset surface loss (`Slice 043`) is simulated-only so far.
- **Deferred Items**: `chapter-list` node parsing in `MpvEngine` (deferred to Slice 096); `MockEngine::emit` rename to `emitEvent` (queued cleanup); `sub-margin-y` `0..500` clamp & composition finalization (deferred to Slice 106).

## 11. Important References

- Standing Agent Instructions: `AGENTS.md`
- 179-Slice Blueprint: `docs/AI_AGENT_SLICES.md`
- Persistent Agent Memory: `docs/agent/GENERAL.md`, `docs/agent/HANDOFF.md`, `docs/agent/FAILED.md`, `docs/agent/states.json`
- Architecture & ADRs: `docs/architecture/OVERVIEW.md`, `docs/architecture/THREADING.md`, `docs/architecture/RENDERING.md`, `docs/decisions/README.md`
- Testing & QA: `docs/contributor/TESTING.md`, `docs/qa/DISPLAY_MATRIX.md`, `docs/qa/A11Y_AUDIT_1.md`, `docs/user/SHORTCUTS.md`
