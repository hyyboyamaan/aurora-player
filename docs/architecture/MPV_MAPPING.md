# libmpv Event & Error Mapping — Aurora Player *(Provisional Codename)*

All `libmpv` events and error codes are translated inside `src/playback/mpv/` (`MpvEventMapper`) into closed domain `EngineEvent`s. No `mpv` types ever leave `src/playback/mpv/`.

## 1. Event Mapping Table

| `libmpv` Event | Condition / Detail | Emitted `EngineEvent`(s) |
|---|---|---|
| `MPV_EVENT_START_FILE` | — | `StateChanged{current -> Loading}` |
| `MPV_EVENT_FILE_LOADED` | — | `StateChanged{current -> Playing}` |
| `MPV_EVENT_PLAYBACK_RESTART` | — | `BufferingChanged{false}`, `StateChanged{Buffering -> Playing}` (if buffering) |
| `MPV_EVENT_END_FILE` | `EOF` | `EndOfFile{Natural}`, `StateChanged{current -> Ended}` |
| `MPV_EVENT_END_FILE` | `STOP` / `QUIT` | `EndOfFile{Stopped}`, `StateChanged{current -> Idle}` |
| `MPV_EVENT_END_FILE` | `REDIRECT` | `EndOfFile{Redirect}` |
| `MPV_EVENT_END_FILE` | `ERROR` | `EndOfFile{Error}`, `StateChanged{current -> Error}`, `events::Error` |
| `MPV_EVENT_PROPERTY_CHANGE` | `time-pos` | `PositionChanged{PlaybackPosition}` |
| `MPV_EVENT_PROPERTY_CHANGE` | `duration` | `DurationChanged{optional<ms>}` |
| `MPV_EVENT_PROPERTY_CHANGE` | `pause` | `StateChanged{Playing <-> Paused}` |
| `MPV_EVENT_PROPERTY_CHANGE` | `paused-for-cache` | `BufferingChanged`, `StateChanged{Playing <-> Buffering}` |
| `MPV_EVENT_PROPERTY_CHANGE` | Other valid property | `PropertyChanged{name, value}` |
| `MPV_EVENT_LOG_MESSAGE` | — | Forwarded to `ILogger` (paths/URLs redacted) |
| `MPV_EVENT_CLIENT_MESSAGE` | Non-empty args | `PropertyChanged{"client-message", arg0}` |
| Unknown / Malformed | — | Ignored safely + `AURORA_LOG_DEBUG` |

## 2. End-File Error Mapping

| `MpvEndFileErrorKind` | `ErrorCode` | `userMessageKey` | `retryable` |
|---|---|---|---|
| `UnsupportedFormat` | `FileUnsupportedFormat` | `error.file.unsupported_format` | `false` |
| `NotFound` | `FileNotFound` | `error.file.not_found` | `false` |
| `PermissionDenied` | `FilePermissionDenied` | `error.file.permission_denied` | `false` |
| `Network` | `NetworkUnreachable` | `error.network.unreachable` | `true` |
| `DecodeFailure` | `PlaybackDecoderError` | `error.playback.decode_failed` | `false` |
| `Generic` | `PlaybackOpenFailed` | `error.playback.open_failed` | `false` |
