# Threading & Dispatch Model — Aurora Player *(Provisional Codename)*

## 1. Thread Ownership Table

| Thread / Pool | Owner | Responsibilities | Forbidden Actions |
|---|---|---|---|
| **UI / Qt Main Thread** | `src/ui/` + Qt Event Loop | QML scene bindings, view models, input events, rendering coordination. | Blocking disk I/O, SQLite queries, network I/O, synchronous `mpv_wait_event`. |
| **Application Control** | `src/app/` (Main Thread / `IDispatcher`) | Orchestrates use cases under a plain non-recursive `std::mutex`, dispatches to `IPlaybackEngine` / stores without holding locks across calls. | Holding `mutex_` across `IPlaybackEngine` calls or blocking waits on worker tasks. |
| **Engine / mpv-Event Thread** | `src/playback/mpv/` (Slice 032) | Polls `mpv_wait_event`, translates events, posts immutable `EngineEvent`s via `IDispatcher`. | Touching QML objects/UI state directly, or synchronous re-entrant event delivery inside `IPlaybackEngine` commands. |
| **DB Thread / Serialized Pool** | `src/persistence/` | Owns SQLite connections (WAL mode), executes migrations and queries. | Running on the Qt Main Thread. |
| **Worker Pool** | Background `std::thread` / pool | Playlist parsing, file probing, thumbnailing; posts immutable results via `IDispatcher`. | Calling `IPlaybackEngine` or mutating UI state directly. |

## 2. Mandatory Cross-Thread Rules

1. **No blocking calls on the UI thread**: All I/O and long-running work run off the UI thread and deliver results asynchronously via `IDispatcher::post(...)`.
2. **No engine calls from arbitrary threads**: Commands to `IPlaybackEngine` originate from the Application control boundary (`PlaybackService` releases its `std::mutex` before invoking `IPlaybackEngine`).
3. **No synchronous re-entrant event delivery**: `IPlaybackEngine` implementations and test doubles (`MockEngine`) must deliver `EngineEvent`s asynchronously via `IDispatcher::post(...)`, never re-entrantly inside an active `IPlaybackEngine` command; `PlaybackService` rejects same-thread re-entrant delivery with `ErrorCode::InternalInvalidState`.
4. **Immutable / message-passed cross-thread data**: Cross-thread payloads must be copied or moved as value types; shared mutable state without synchronization is forbidden.
5. **Debug-only thread affinity**: Adapters and view models assert owning-thread affinity in debug builds via `AURORA_ASSERT_THREAD_AFFINITY(...)` (`ThreadAffinity.hpp`).
