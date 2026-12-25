# Android MediaSession & Background Playback Policy (Slice 067)

Implemented by `MediaSessionPolicy` (`src/platform/AndroidMediaSession.cpp`) and `AuroraMediaService` (`apps/android/android-package/src/org/example/aurora/AuroraMediaService.java`).

## Policy

- **Audio in background**: Continues by default while playing, promoting `AuroraMediaService` (`foregroundServiceType="mediaPlayback"`).
- **Video in background**: Pauses by default; optionally continues audio-only if configured (`continueVideoAsAudioOnly`).
- **Prompt teardown**: Foreground service and wakelock stop immediately when playback pauses, stops, becomes idle, or the task is removed (`onTaskRemoved`).
- **Android 13+ (`API >= 33`)**: Requests `POST_NOTIFICATIONS` before posting media controls.
- **Lock-screen privacy**: Optionally masks media title to `"Aurora Player"` when lock-screen privacy is enabled (`privacyHideLockScreenTitle`).
