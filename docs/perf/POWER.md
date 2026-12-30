# Background & Battery Policy (Slice 140)

## 1. Timer & Worker Ownership

| Component | Owner | Stop Condition |
|---|---|---|
| Library scanner | `CatalogScanner` | `policy.allowLibraryScans == false` (`Background*` or `batterySaver`) |
| Thumbnail generator | `ThumbnailCache` | `policy.allowThumbnailing == false` (`Background*` or `batterySaver`) |
| Audio visualization | `PlayerScreen` / `PlaybackViewModel` | `!ForegroundPlaying` or `batterySaver` |
| Stats overlay polling | `StatsOverlay` | `!ForegroundPlaying` |
| Overlay auto-hide timer | `PlayerScreen` | Single-shot (`3 s`), stops when overlay hidden or pointer over controls |

## 2. `AppActivityState` Gating (`AppActivityController`)

- **`ForegroundPlaying`**: All visual/playback features active unless OS battery saver is active.
- **`ForegroundIdle`**: Visualization and stats polling stop immediately.
- **`BackgroundAudio`**: Audio continues; scans, thumbnails, visualization, stats polling, and UI animations stop (`0` UI wakeups).
- **`BackgroundIdle`**: All background timers and workers stop (`0` wakeups).
- **Battery-Saver Override**: Pauses library scans, thumbnail generation, visualization, and non-essential animations even while in foreground.
