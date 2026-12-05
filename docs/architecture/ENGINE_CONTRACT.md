# PlaybackEngine Contract — Aurora Player *(Provisional Codename)*

## 1. Design Rationale

- **Synchronous `Result<>` + Event Stream**: Every command on `IPlaybackEngine` returns `aurora::domain::errors::Result<...>` synchronously so callers can immediately handle invalid inputs, unsupported capabilities, or post-shutdown calls without per-call callback pyramids. Asynchronous playback progression (`StateChanged`, `PositionChanged`, `DurationChanged`, `TracksChanged`, `EndOfFile`, `Error`, `PropertyChanged`, `BufferingChanged`) is delivered through the closed `EngineEvent` variant via `IEngineEventListener`.
- **Zero Backend Leakage**: `src/playback/interface/` includes only `src/domain/` and C++20 standard library headers — never Qt or backend decoder headers.

## 2. Threading & Lifetime Contract

See [`docs/architecture/THREADING.md`](THREADING.md) for the full thread-ownership table and cross-thread dispatch rules (`IDispatcher`, `SerialQueue`, and `ThreadAffinityChecker`).

- **Control Calls**: Invoked from the Application layer; implementations synchronize internal state.
- **Event Callbacks**: `onEngineEvent(const EngineEvent&)` may fire on an internal adapter thread. Listeners must marshal UI updates to the Qt Main Thread and must **never** call `shutdown()` synchronously inside `onEngineEvent`.
- **Shutdown**: `shutdown()` is idempotent and `noexcept`. Any command invoked after `shutdown()` returns `Result::err(ErrorCode::InternalInvalidState)` — never undefined behavior.

## 3. State Behavior Table

| Call | `Idle` | `Loading` | `Playing` | `Paused` | `Buffering` | `Ended` | `Error` | `Post-Shutdown` |
|---|---|---|---|---|---|---|---|---|
| `load()` | Starts load -> `Loading` | Replaces load -> `Loading` | Stops & loads -> `Loading` | Stops & loads -> `Loading` | Stops & loads -> `Loading` | Loads -> `Loading` | Clears error & loads -> `Loading` | `InternalInvalidState` |
| `play()` | `InternalInvalidState` | Clears `startPaused` | No-op (`Ok`) | Resumes -> `Playing` | Clears pause intent | Replays or `InternalInvalidState` | `InternalInvalidState` | `InternalInvalidState` |
| `pause()` | `InternalInvalidState` | Sets `startPaused` | Pauses -> `Paused` | No-op (`Ok`) | Sets pause intent -> `Paused` | `InternalInvalidState` | `InternalInvalidState` | `InternalInvalidState` |
| `stop()` | No-op (`Ok`) | Cancels -> `Idle` | Stops -> `Idle` | Stops -> `Idle` | Cancels -> `Idle` | Resets -> `Idle` | Resets -> `Idle` | `InternalInvalidState` |
| `seek()` | `InternalInvalidState` | `InternalInvalidState` or deferred | Seeks (`Ok` / `PlaybackSeekFailed`) | Seeks (`Ok` / `PlaybackSeekFailed`) | Seeks (`Ok` / `PlaybackSeekFailed`) | Seeks & resumes/pauses or `InternalInvalidState` | `InternalInvalidState` | `InternalInvalidState` |
| `setVolume()` / `setMute()` | `Ok` (persists) | `Ok` | `Ok` | `Ok` | `Ok` | `Ok` | `Ok` | `InternalInvalidState` |
| `setSpeed()` | `Ok` (persists) | `Ok` | `Ok` | `Ok` | `Ok` | `Ok` | `Ok` | `InternalInvalidState` |
| `selectTrack()` / `addExternalSubtitle()` | `InternalInvalidState` | `Ok` / `InternalInvalidState` | `Ok` / `PlaybackTrackNotFound` | `Ok` / `PlaybackTrackNotFound` | `Ok` / `PlaybackTrackNotFound` | `InternalInvalidState` | `InternalInvalidState` | `InternalInvalidState` |
| `setAudioDelay()` / `setSubtitleDelay()` | `Ok` (persists) | `Ok` | `Ok` | `Ok` | `Ok` | `Ok` | `Ok` | `InternalInvalidState` |
| `getProperty()` / `setProperty()` | `Ok` / `ConfigurationInvalid` | `Ok` / `ConfigurationInvalid` | `Ok` / `ConfigurationInvalid` | `Ok` / `ConfigurationInvalid` | `Ok` / `ConfigurationInvalid` | `Ok` / `ConfigurationInvalid` | `Ok` / `ConfigurationInvalid` | `InternalInvalidState` |
| `shutdown()` | Transitions to shut-down (`noexcept`) | Same | Same | Same | Same | Same | Same | Idempotent no-op |
