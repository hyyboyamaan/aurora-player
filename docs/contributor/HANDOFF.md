# Aurora Player — Contributor Handoff Notes

- **Slice Blueprint**: [`docs/AI_AGENT_SLICES.md`](../AI_AGENT_SLICES.md) (162-slice blueprint) is the only source of slice numbers; the repository layout in [`AGENTS.md`](../../AGENTS.md) is authoritative over the blueprint's paths.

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
  - **042** (`cc83bb0`): `IVideoRenderer`, `MpvVideoRenderer`, `VideoSurface` (`QQuickFramebufferObject`), forced `QSGRendererInterface::OpenGL`, and `ui.render_smoke` (pixel-verified non-black frame).
  - **043** (`fix(ui): harden render lifecycle across resize and shutdown`):
    - Added `RenderResourceCounters` (`contextsCreated/Destroyed`, `framebuffersCreated/Destroyed`, `texturesCreated/Destroyed`) to `IVideoRenderer` + `MpvVideoRenderer` + `VideoSurfaceRenderer` + `MpvEngine::shutdown()` (`assertAllZero`).
    - Preserved `mpv_render_context` across rapid resize, zero-size minimize/restore, monitor moves, and fullscreen toggles (`contextsCreated == 1`).
    - Added surface-loss recovery & non-modal `surfaceNotice` (`notice.video.surface_lost_recovering` -> `notice.video.surface_recovered` / `error.video.surface_lost`) — **simulated only (`FakeVideoRenderer`); real GPU reset / display sleep not yet tested on hardware**.
    - Added headless `ui.render_lifecycle` (resize storm, 3 shutdown paths, surface-loss recover/error; runs on Linux ASan/TSan CI) and windowed 500-toggle `ui.render_stress` (`needs-hw;interactive-session-only`, excluded from headless Linux CI via `-LE needs-hw`).
  - **044** (`test(playback): add real MpvEngine + PlaybackService integration suite`):
    - Exercised `PlaybackService` + `MpvEngine` (`vo=null`, `ao=null`, `config=no`, `load-scripts=no`) against real `ffmpeg`-generated fixtures in `tests/playback/test_mpv_integration.cpp` via the `PlaybackScenario` DSL (`tests/playback/support/PlaybackScenario.hpp`: hard per-scenario timeout, `needs-hw` flag, timing JSON output at `build/dev-debug/playback_scenario_timings.json`; `playback.mpv_integration`, 8 test cases / 123 assertions).
    - **Findings**:
      1. *Small bug (fixed in `f509534`)*: `PlaybackService::selectTrack` searched `tracks_` by `t.id == *trackId` without matching `t.kind == kind`, failing on real `libmpv` per-kind IDs (`vid=1`, `aid=1`, `sid=1`). Fixed to match `(id, kind)` first before reporting `track_wrong_kind`.
      2. *Seek-from-`Ended` (resolved in `MpvEngine` & `PlaybackService::seek`)*: `MpvEngine::seek` now remembers `lastLocator` and, when in `Ended`, reloads via mpv 0.42 `loadfile <url> replace -1 start=<sec>` while keeping `idle=yes` and `MPV_EVENT_END_FILE` unchanged. `PlaybackService::seek` now transitions `Ended -> Playing` only after `engine_.seek()` succeeds (tested with a failing-seek engine in `tests/app/test_seek.cpp`). `driveToEnded` enabled in `tests/playback/test_mpv_contract.cpp` (`75 assertions in 4 test cases`, section 2b passes).
    - **Flakiness Policy**: Zero arbitrary `sleep()` delays (event-driven predicates + hard per-scenario `PlaybackScenario::timeout`); no retry-until-pass masking in CI; deterministic synthetic `ffmpeg` fixtures + isolated `MpvEngine` (`config=no`, `load-scripts=no`, `vo=null`, `ao=null`, `allowNetwork=false`); hardware-dependent scenarios must carry `needsHw = true` / `[needs-hw]`.
    - **Deferred to Slice 096**: `chapter-list` node parsing in `MpvEngine`.

## 2. Slice 044 Resolution of Deferred Items

All items previously deferred to Slice 044 are now resolved or closed:
- **MP4/MKV/audio-only seeks & `Ended -> Playing` resume** → Converted to scenario `real_media_seeks_mp4_mkv_audio_ended` (`h264_aac.mp4`, `hevc.mkv`, `audio.flac`, `audio.mp3`, `audio.opus`, `av1.mkv`) + `playback.mpv_contract` section 2b.
- **Live / unknown-duration stub seek** → **Closed**: `MpvEngine` runs offline (`allowNetwork=false`) on finite synthetic `ffmpeg` fixtures; pass-through unknown-duration clamping remains verified in `tests/app/test_seek.cpp` via `MockEngine`.
- **Open/decode valid, corrupt (`zero_duration_corrupt.mp4`), truncated (`truncated.mp4`), & natural `EndOfFile`** → Converted to scenarios `open_transport_and_real_eof` and `corrupt_and_truncated_recovery`.
- **Real-mpv audio controls (`volume`, `mute`, `speed`, pitch)** → Converted to scenario `volume_mute_speed_pitch_roundtrip`.
- **Real multi-track MKV (`aid`/`sid`/`vid`)** → Converted to scenario `multitrack_mkv_live_aid_sid_vid` (`multi_track.mkv`).
- **Real external subtitle checks (SRT, ASS via `sub-add`)** → Converted to scenario `external_subtitle_srt_ass_load_remove` (`sample_utf8.srt`, `sample_styled.ass`).
- **Real-playback delay checks (`audio-delay`, `sub-delay`)** → Converted to scenario `audio_sub_delay_preload_and_live`.
- **Real-media queue checks (auto-advance, `RepeatMode`, error-skip)** → Converted to scenario `queue_auto_advance_repeat_error_guard`.

## 3. Concurrency & Contract Hygiene

- `PlaybackService` uses a plain `std::mutex` (no `std::recursive_mutex`) and guards against synchronous/re-entrant `IEngineEventListener::onEngineEvent()` delivery during active `engine_.*` calls (`error.engine.reentrant_delivery`).
- `MockEngine` uses a plain `std::mutex` and delivers `EngineEvent`s asynchronously via `aurora::app::concurrency::IDispatcher` (`ManualDispatcher` by default, pumpable via `MockEngine::pumpEvents()` or an injected `ManualDispatcher`).
- **Queued refactor (`MockEngine::emit`)**: Rename `MockEngine::emit` (e.g., to `emitEvent`) so it does not collide with Qt's `emit` macro and the `// clang-format off` include-order workaround in `tests/ui/test_viewmodel.cpp` can be removed in a small refactor commit later.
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

- **Next**: **Slice 045** (or next Phase 2/3 slice) — `ui.render_smoke` and `ui.render_stress` remain **BLOCKED** on headless Linux CI (`ubuntu-24.04` `QT_QPA_PLATFORM=offscreen` has no interactive GPU/display session) and are verified on Windows (`QT_QPA_PLATFORM=windows`).
- **Later**: **Slice 042** prerequisite (add ASan preset + Linux ASan/TSan CI job in `.github/workflows/ci.yml`), and **Slice 044** (real-media `libmpv` + `ffmpeg` fixture seeks/open checks listed in Section 2).

## 7. Phase 2 Gate & First Playable Vertical Slice (Slice 045)

- **Slice 045 (`feat(ui): first playable vertical slice`)**:
  - Wired `MpvEngine` (`vo="libmpv"`) + `PlaybackService` + `PlaybackObserverBridge` + `PlaybackViewModel` into `apps/desktop/main.cpp` (preserving `AURORA_SMOKE_TEST_EXIT` for headless `ui.shell_smoke` and destroying QML/`VideoSurface` before `MpvEngine::shutdown()`).
  - Built minimal `src/ui/qml/PlayerScreen.qml` (Open File `FileDialog`, `VideoSurface`, Play/Pause, seek `Slider` with elapsed/total labels, Mute, volume `Slider`, inline error banner) and `Main.qml` (`pragma ComponentBehavior: Bound`).
  - Extended `tools/scripts/check_boundaries.py` with `[qml-boundary-forbidden]` for `.qml` files under `src/`, and updated `tools/scripts/lint.ps1` / `lint.sh` to run `qmllint -I <build>/apps/desktop`.
  - Added `tools/scripts/e2e-smoke.ps1` (`ui.e2e_smoke`, labeled `needs-hw;interactive-session-only`) and `docs/contributor/QUICKSTART.md`.
- **Command to see the player play a video (Windows / MSYS2 UCRT64)**:
  ```powershell
  $env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
  $env:QT_QPA_PLATFORM = "windows"
  .\build\dev-debug\aurora_desktop.exe .\build\dev-debug\fixtures\chapters.mkv
  ```
- **Flaky `ui.render_smoke` Root Cause & Fix**:
  - *Root cause*: `tests/ui/test_render_smoke.cpp` previously waited on a wall-clock `timer.elapsed() >= 2000` before calling `view.grabWindow()`. Because `ffmpeg`'s `testsrc2` (`chapters.mkv`) animates/scrolls its top color strip over time, fast startup pushed playback past the cyan phase at `(w/3, h/18)` into green `(37, 235, 0)`, so `colorCheckPassed` stayed `false` until `PlaybackState::Ended` (`state=5`) at the 5s timeout.
  - *Fix*: Replaced the 2000ms wall-clock wait with event-driven `surface->renderedFrameCount() >= 3` (verified 20/20 consecutive passes with identical `fnv1a=0xae5eb338632c57eb`).
- **Phase 2 Gate Status**:
  - **Windows (MSYS2 UCRT64, `QT_QPA_PLATFORM=windows`, OpenGL 4.6)**: `38/38` CTest suites (`ui.render_smoke`, `ui.render_lifecycle`, `ui.render_stress`, `ui.e2e_smoke`), `tools/scripts/e2e-smoke.ps1`, `qmllint -I build/dev-debug/apps/desktop` (0 warnings), `check_boundaries.ps1`.
  - **Linux (`ubuntu-24.04` CI, `QT_QPA_PLATFORM=offscreen`, `-LE needs-hw`)**: CI-tested for build and headless tests only (`ui.render_smoke`, `ui.render_stress`, `ui.e2e_smoke` excluded via `needs-hw`).
  - **macOS**: untested.
