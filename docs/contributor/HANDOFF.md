# Aurora Player — Contributor Handoff Notes

## 1. Current State & Branch

- **Branch**: `main`
- **Completed Slices**:
  - **030–034** (`ca9981d` .. `ee34dc4`): libmpv dependency integration, lifecycle adapter, bounded coalescing event pump, event mapper, typed property observation & capability probing.
  - **035** (`173e1f9`): `PlaybackService` media open & basic transport (`open`, `play`, `pause`, `togglePlayPause`, `stop`, `loadGeneration_` stale-event guard, UI state parity).
  - **036** (`3d80d6e` + hygiene pass): Pure-logic seek & `SeekBarModel`:
    - `PlaybackService::seek()` with absolute/relative clamping to `[0, duration]` (pass-through for unknown duration), queued seek during `Loading`/`Buffering`, and `Ended -> Playing` resume.
    - `SeekBarModel` with zero-safe normalized position, scrub suppression & throttling, and `formatMediaTime` / `formatMediaTimeSeconds` with hours rollover and negative/NaN/Inf guards.
    - **Deferred**: Slice 036 instruction 6 (real MP4, MKV, audio-only, and live-stub seeks against real `libmpv` + `ffmpeg`-generated media) is deferred to **Slice 044**.

## 2. Concurrency & Contract Hygiene

- `PlaybackService` uses a plain `std::mutex` (no `std::recursive_mutex`) and guards against synchronous/re-entrant `IEngineEventListener::onEngineEvent()` delivery during active `engine_.*` calls (`error.engine.reentrant_delivery`).
- `MockEngine` uses a plain `std::mutex` and delivers `EngineEvent`s asynchronously via `aurora::app::concurrency::IDispatcher` (`ManualDispatcher` by default, pumpable via `MockEngine::pumpEvents()` or an injected `ManualDispatcher`).
- `EngineContractTests` (`tests/playback/contract/EngineContractTests.hpp`) includes a contract check that seeking from `Ended` resumes playback (`Playing`) when `driveToEnded` is provided.

## 3. Windows Build & Test Toolchain

MSYS2 UCRT64 provides `g++`, `cmake`, `ninja`, and `Catch2`:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
cmake --preset dev-debug
cmake --build --preset dev-debug
ctest --preset dev-debug --output-on-failure
```

Boundary check:

```powershell
pwsh -File scripts/check_boundaries.ps1
```

## 4. Known Untracked / Deferred Items

- Untracked Slice 0 placeholder files/directories in working tree: `src/persistence/`, `src/platform/`, `src/playback/include/`, `src/playback/mpv/README.md`, `src/ui/README.md`.
- `AURORA_BUILD_MPV` and `AURORA_BUILD_UI` are `OFF` by default in `dev-debug`; `libmpv` runtime and Qt 6 UI integration are wired in later slices.

## 5. Next Slice

- **Slice 037**: Volume, mute, playback speed, and audio/subtitle delay.
