# Playback State Machine — Aurora Player *(Provisional Codename)*

> **Generated file**: Do not edit manually. Regenerate via `python3 tools/scripts/export-playback-states.py`.

## 1. Transition Matrix (`State × Event -> Result<Transition>`)

| State \ Event | LoadRequested | Loaded | PlayRequested | PauseRequested | BufferingStarted | BufferingEnded | EndReached | ErrorRaised | StopRequested | Reset |
|---|---|---|---|---|---|---|---|---|---|---|
| **Idle** | Loading | *(invalid)* | *(invalid)* | *(invalid)* | *(invalid)* | *(invalid)* | *(invalid)* | Error | Idle | Idle |
| **Loading** | Loading | Playing | *(invalid)* | *(invalid)* | Buffering | *(invalid)* | *(invalid)* | Error | Idle | Idle |
| **Playing** | Loading | *(invalid)* | Playing | Paused | Buffering | *(invalid)* | Ended | Error | Idle | Idle |
| **Paused** | Loading | *(invalid)* | Playing | Paused | Buffering | *(invalid)* | Ended | Error | Idle | Idle |
| **Buffering** | Loading | *(invalid)* | Buffering | Paused | Buffering | Playing | Ended | Error | Idle | Idle |
| **Ended** | Loading | *(invalid)* | Playing | *(invalid)* | *(invalid)* | *(invalid)* | *(invalid)* | Error | Idle | Idle |
| **Error** | Loading | *(invalid)* | *(invalid)* | *(invalid)* | *(invalid)* | *(invalid)* | *(invalid)* | *(invalid)* | *(invalid)* | Idle |

## 2. Recovery & Boundary Rules

- **Error recovery**: Only `LoadRequested` (`-> Loading`) and `Reset` (`-> Idle`) leave `Error`. All other events return `InternalInvalidState`.
- **Ended behavior**: `PlayRequested` replays (`-> Playing`); `LoadRequested` loads the next item (`-> Loading`); `StopRequested` / `Reset` return to `Idle`.
- **Invalid transitions**: Return `Result::err(ErrorCode::InternalInvalidState)` without throwing or mutating state.
