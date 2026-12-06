# Gapless Playback & Prefetch — Design Note (Slice 041)

- **Status**: Capability flag only (`PlaybackCapability::Gapless`, **false by default** in `PlaybackCapabilities::allMvpDesktop()`).
- **Current behavior**: Track transitions between queue items use discrete `PlaybackService::open()` calls triggered on `EndOfFileReason::Natural`.
- **Future design**: When a backend (e.g., `libmpv` `playlist` / `prefetch-playlist`) advertises `PlaybackCapability::Gapless`, `PlaybackService` will push the next `MediaLocator` ahead of `EndOfFile` via a dedicated `prefetchNext(...)` hook on `IPlaybackEngine` while preserving `loadGeneration_` tracking across seamless transitions.
