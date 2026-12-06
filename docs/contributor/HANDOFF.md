# Aurora Player — Contributor Handoff Notes

## 1. Current State & Branch

- **Branch**: `main`
- **Completed Slices**:
  - **030–034** (`ca9981d` .. `ee34dc4`): libmpv dependency integration, lifecycle adapter, bounded coalescing event pump, event mapper, typed property observation & capability probing.
  - **035** (`173e1f9`): `PlaybackService` media open & basic transport (`open`, `play`, `pause`, `togglePlayPause`, `stop`, `loadGeneration_` stale-event guard, UI state parity).
  - **036** (`3d80d6e` + hygiene pass + `b81c87b`): Pure-logic seek & `SeekBarModel`:
    - `PlaybackService::seek()` with absolute/relative clamping to `[0, duration]` (pass-through for unknown duration), queued seek during `Loading`/`Buffering`, and `Ended -> Playing` resume.
    - `SeekBarModel` with zero-safe normalized position, scrub suppression & throttling, and `formatMediaTime` / `formatMediaTimeSeconds` with hours rollover and negative/NaN/Inf guards.
    - Stop/reopen during queued and in-flight seek covered in `tests/app/test_seek.cpp`.
    - `docs/architecture/THREADING.md` updated (`562415d`) to match plain `std::mutex` + async `IDispatcher::post(...)` delivery + re-entrant delivery rejection.
  - **037** (`feat(app): add volume, mute, and speed controls`):
    - `PlaybackService` volume (`0.0..1.0`, optional soft-boost `0.0..1.5` off by default with `clippingWarning()`), mute/unmute exact restoration, volume-while-muted rule, speed (`0.25..4.0` + `kSpeedPresets` + `stepSpeed`), strict NaN/Inf/out-of-range rejection (`ErrorCode::ConfigurationInvalid`), capability-gated `PitchCorrection`, and throttled `ISettingsStore` persistence (**global** across sessions via `playback.defaultVolume`, `playback.muted`, `playback.defaultSpeed`, `playback.softBoostEnabled`, `playback.pitchCorrectionEnabled`).
    - `AudioControlsModel` with `IClock` slider debouncing, echo suppression (`PropertyChanged` -> `PlaybackService` -> `IPlaybackServiceObserver` -> UI with zero feedback loop), and capability-disabled pitch toggle.
    - `PlaybackViewModel` updated with `clippingWarning`, `pitchCorrectionSupported`, `pitchCorrectionEnabled`, and marshaled update hooks.
  - **038** (`feat(app): add audio and subtitle track selection`):
    - `PlaybackService::selectTrack` & `tracks()` with track-id/kind validation, `EngineCallScope` in-flight track-list re-validation, 4-tier default-selection policy (user language -> forced subtitle -> container default -> first audio / off subtitle), mid-playback `TracksChanged` retention/invalidation, and privacy-gated per-item preference persistence (`privacy.recordHistory`).
    - `TrackInfo::displayName()` sanitized for ASCII/C1 control characters and UTF-8-safely capped at 128 bytes.
    - `src/playback/mpv/MpvPropertyTable.{hpp,cpp}` maps `Audio`/`Subtitle`/`Video` selections to `aid`/`sid`/`vid` (`"no"` when off), tested via `FakePropertyBackend`.
  - **039** (`feat(app): add external subtitle loading`):
    - `IPlaybackService` / `PlaybackService::addExternalSubtitle(locator, selectNow, onDone)` and `removeExternalSubtitle(trackId)` with pre-engine validation (10 MB size cap, `.srt`/`.ass`/`.ssa`/`.vtt`/`.sub` allow-list, readability, binary check).
    - `SubtitleLoader`: pure `detectSubtitleEncoding` (UTF-8, UTF-8/UTF-16 LE/BE BOMs, fallback codepage setting empty by default, replacement-character ratio `> 5%` poor-decode warning) and pure `discoverSiblingSubtitles` policy (OFF by default).
    - `src/playback/mpv/MpvPropertyTable.{hpp,cpp}` maps `sub-add` to discrete argv items (`{"sub-add", path, "select"|"auto"}`), tested via `FakePropertyBackend`.
  - **040** (`feat(app): add subtitle and audio delay controls`):
    - `PlaybackService::setSubDelay`, `setSubDelaySeconds`, `adjustSubDelay`, `resetSubDelay`, `setAudioDelay`, `setAudioDelaySeconds`, `adjustAudioDelay`, `resetAudioDelay`, and `reapplyDelaysAfterEngineRecreation`: +/-60 s bounds, 50 ms / 100 ms steps, strict NaN/Inf/overflow rejection (`ErrorCode::ConfigurationInvalid`), echo-suppressed `audio-delay` / `sub-delay` `PropertyChanged` handling, and `EngineCallScope` race safety.
    - Persistence semantics: **per-session by default** (reapplied after initial load & engine recreation; reset to `0 ms` on a new file), **per-item only when `privacy.recordHistory` is enabled** (`history.delay.<hash>.{audioMs,subMs}`).
    - `PlaybackViewModel` updated with `audioDelayMs`, `subDelayMs`, `minDelayMs`, `maxDelayMs`, and marshaled update hooks.
  - **041** (`feat(app): wire playback queue to engine`):
    - Connected `PlaybackQueue` to `PlaybackService`: `openCurrentQueueItem`, `playQueueIndex`, `next`, `previous`, `moveQueueItem`, `removeFromQueue`, `clearQueue`, and `setRepeatMode`.
    - Auto-advance only on `EndOfFileReason::Natural` (never on user `stop`, `EndOfFileReason::Stopped`, or error); `RepeatMode::Off` / `One` (in-place seek when `Seek` capable, reload fallback otherwise) / `All`.
    - Error policy skips failed items with notification and terminates all-error queues after one full pass (`error.queue.all_items_failed`).
    - Added `PlaybackCapability::Gapless` (false by default) and design note in `docs/architecture/GAPLESS.md`.
  - **044** (`test(playback): add real MpvEngine + PlaybackService integration suite`):
    - Exercised `PlaybackService` + `MpvEngine` (`vo=null`, `ao=null`, `config=no`, `load-scripts=no`) against real `ffmpeg`-generated fixtures in `tests/playback/test_mpv_integration.cpp` (`playback.mpv_integration`, 8 test cases / 107 assertions): open/transport/real `EndOfFileReason::Natural`, corrupt/truncated recovery, MP4/MKV/FLAC/MP3/OPUS seeks, volume/mute/speed, multi-track MKV `aid`/`sid`/`vid` switching, external SRT/ASS loading & removal, pre-load & live audio/sub delays, and multi-file queue auto-advance/repeat/error-skip.
    - **Findings**:
      1. *Small bug (fixed)*: `PlaybackService::selectTrack` searched `tracks_` by `t.id == *trackId` without matching `t.kind == kind`, which failed on real `libmpv` per-kind IDs (`vid=1`, `aid=1`, `sid=1`). Fixed to match `(id, kind)` first before reporting `track_wrong_kind`.
      2. *Larger finding (not changed silently)*: Direct `seek()` from `PlaybackState::Ended` fails on real `libmpv` because `MpvEngine` runs with `idle=yes` (not `keep-open=yes`), so `mpv` unloads the file when `MPV_EVENT_END_FILE` fires. Needs a design choice between reload-and-seek on `Ended` vs `keep-open=yes` + `eof-reached` observation.
    - **Deferred to Slice 096**: `chapter-list` node parsing in `MpvEngine`.

## 2. Deferred to Slice 044

- **Real-media seeks** (Slice 036 instruction 6) against `libmpv` + `ffmpeg`-generated media:
  - MP4 container seek (exact and keyframe)
  - MKV container seek (exact and keyframe)
  - Audio-only seek (e.g., FLAC/AAC/MP3)
  - Live / unknown-duration stub seek
- **Other skipped real-fixture checks**:
  - `test_playback_transport.cpp`: real-`MpvEngine` open/decode checks on valid, corrupt (`zero_duration_corrupt.mp4`), and truncated (`truncated.mp4`) media fixtures (currently exercised against `MockEngine`, with the `build/fixtures/` block skipped when `build/fixtures/` is absent from the test CWD).
  - `test_seek.cpp`: real-demuxer keyframe vs exact seek accuracy and duration probing (currently exercised against `MockEngine` + `FakeAppClock`).
- **Real-mpv audio controls (Slice 037)**:
  - `MpvEngine` round-trip verification for `volume`, `mute`, `speed`, and `audio-pitch-correction` properties against real `libmpv` (currently exercised against `MockEngine` + `ManualDispatcher` + `FakeAppClock`).
- **Real multi-track MKV checks (Slice 038)**:
  - Multi-track MKV audio/subtitle enumeration and live `aid`/`sid`/`vid` switching against real `libmpv` (currently exercised against `MockEngine` and `FakePropertyBackend`).
- **Real external subtitle checks (Slice 039)**:
  - Loading and rendering real SRT and ASS external subtitle files via `libmpv` `sub-add` (currently exercised against `MockEngine`, in-memory byte buffers, `FakePropertyBackend`, and an in-memory filesystem).
- **Real-playback delay checks (Slice 040)**:
  - Verifying `audio-delay` and `sub-delay` synchronization against real `libmpv` playback (currently exercised against `MockEngine` and `ManualDispatcher`).
- **Real-media queue checks (Slice 041)**:
  - Playing through a real multi-file queue and repeat modes against real `libmpv` + `ffmpeg` media fixtures (currently exercised via `MockEngine` scripted timelines).

## 3. Concurrency & Contract Hygiene

- `PlaybackService` uses a plain `std::mutex` (no `std::recursive_mutex`) and guards against synchronous/re-entrant `IEngineEventListener::onEngineEvent()` delivery during active `engine_.*` calls (`error.engine.reentrant_delivery`).
- `MockEngine` uses a plain `std::mutex` and delivers `EngineEvent`s asynchronously via `aurora::app::concurrency::IDispatcher` (`ManualDispatcher` by default, pumpable via `MockEngine::pumpEvents()` or an injected `ManualDispatcher`).
- **Listener lifetime note (`MockEngine` vs `MpvEventPump`)**: `MockEngine::emit()` previously captured raw `IEngineEventListener*` in queued `ManualDispatcher` lambdas, causing a use-after-free segfault when `PlaybackService` unsubscribed/destroyed before `pumpAll()`; fixed with shared `ListenerState`. `MpvEventPump` joins its dedicated thread in `~MpvEventPump()` before handle destruction, so its own loop is safe—**however**, once `MpvEngine` posts `EngineEvent`s onto a UI/app `IDispatcher`, it must use the same `shared_ptr<ListenerState>` / `weak_ptr` guard so queued events never touch an unsubscribed listener.
- `EngineContractTests` (`tests/playback/contract/EngineContractTests.hpp`) includes a contract check that seeking from `Ended` resumes playback (`Playing`) when `driveToEnded` is provided.

## 4. Windows Build & Test Toolchain

MSYS2 UCRT64 provides `g++`, `cmake`, `ninja`, and `Catch2`:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
cmake --preset dev-debug
cmake --build --preset dev-debug
ctest --preset dev-debug --output-on-failure
```

Boundary check:

```powershell
pwsh -File tools/scripts/check_boundaries.ps1
```

## 5. Known Untracked / Deferred Items

- Untracked Slice 0 placeholder files/directories in working tree: `src/persistence/`, `src/platform/`, `src/playback/include/`, `src/playback/mpv/README.md`, `src/ui/README.md`.
- Real tree is authoritative (`AGENTS.md` and `docs/architecture/OVERVIEW.md` updated to match); duplicate `docs/architecture/adr/` ADRs merged into `docs/decisions/` (`0009`, `0010`) and `scripts/check_boundaries.ps1` moved to `tools/scripts/check_boundaries.ps1`.
- **CI gap (needed before Slice 042)**: `.github/workflows/ci.yml` runs `build-and-test` on `ubuntu-24.04` (`ci-linux`), but has **no ASan preset (`CMakePresets.json`) or Linux ASan/TSan sanitizer CI job** yet (`CMakePresets.json` only has `tsan`).
- `AURORA_BUILD_MPV` and `AURORA_BUILD_UI` are auto-enabled in `dev-debug` via `AURORA_AUTO_ENABLE_BACKENDS=ON` when Qt 6 and `libmpv` are found (`core=ON tests=ON ui=ON mpv=ON`, 33 CTest suites total).
- **Local MSYS2 UCRT64 toolchain (rolling, NOT reproducible)**:
  - `mingw-w64-ucrt-x86_64-qt6-base` `6.12.1-2`, `qt6-declarative` `6.12.1-1`, `qt6-shadertools` `6.12.1-1`, `qt6-svg` `6.12.1-1`
  - `mingw-w64-ucrt-x86_64-mpv` `0.42.0-2` (client API `2.6`, `msys2-package, not hash-pinned`)
  - `mingw-w64-ucrt-x86_64-ffmpeg` `9.1-2`, `gcc` `16.2.0-7`
- **Real verification results**:
  - `ui.shell_smoke` (027), `ui.viewmodel` (028), `playback.mpv_link` (030), and `playback.mpv_lifecycle` (031 — 200 `mpv_create`/`mpv_initialize`/`mpv_destroy` cycles) **PASS** (`32/33` CTest passed).
  - `ui.shell_smoke` (027), `ui.viewmodel` (028), `playback.mpv_link` (030), `playback.mpv_lifecycle` (031 — 200 cycles), and `playback.mpv_contract` (031 — `EngineContractTests`, re-entrancy, typed `getProperty`, and live `multi_track.mkv` `TracksChanged`) **ALL PASS** (`33/33` CTest passed).
  - **OpenGL offscreen**: `QT_QPA_PLATFORM=windows` creates a real `QOpenGLContext` (`Intel(R) Iris(R) Xe Graphics`, OpenGL `4.6.0 - Build 31.0.101.4032`), whereas `QT_QPA_PLATFORM=offscreen` fails (`opengl32sw.dll` is not present). Unattended render smoke tests can run under `QT_QPA_PLATFORM=windows`.
- **MpvEngine `IPlaybackEngine` Method Status**:
  - **Real `libmpv`**: `load`, `play`, `pause`, `stop`, `seek` (incl. `Ended`), `setVolume`, `setMute`, `setSpeed`, `selectTrack`, `addExternalSubtitle`, `setAudioDelay`, `setSubtitleDelay`, `getProperty` (typed via `MPV_FORMAT_NODE`: `bool`/`int64_t`/`double`/`std::string`), `setProperty`, `subscribe`/`unsubscribe`, `shutdown`, `observationSession`, and `eventPump` (`MpvEventMapper` + live `track-list` node parsing + `pumpEvents()`).
  - **Partial / Deferred to Slice 096**: `chapter-list` node parsing in `PollFn` is not yet wired (deferred to Slice 096).

## 6. Next Slice / What Is Left

- **Next**: **Slice 042** (Sanitizer & CI hardening / next Phase 2/3 slice) — not started.
- **Later**: **Slice 042** prerequisite (add ASan preset + Linux ASan/TSan CI job in `.github/workflows/ci.yml`), and **Slice 044** (real-media `libmpv` + `ffmpeg` fixture seeks/open checks listed in Section 2).
