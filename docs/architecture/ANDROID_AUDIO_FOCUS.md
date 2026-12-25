# Android Audio Focus Architecture (Slice 066)

Implemented by `AudioFocusMapper` (`src/platform/AndroidAudioFocus.cpp`) and `AudioFocusHelper` (`apps/android/android-package/src/org/example/aurora/AudioFocusHelper.java`).

```text
Playing
  |-- AUDIOFOCUS_LOSS / BECOMING_NOISY --> Paused (pausedByFocus=true)
  |-- AUDIOFOCUS_LOSS_TRANSIENT ---------> Paused (pausedByFocus=true)
  |-- AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK -> Playing (ducked=true, volume * 0.25)
  '-- User manual pause ------------------> Paused (userManualPause=true, pausedByFocus=false)

Paused (pausedByFocus=true)
  '-- AUDIOFOCUS_GAIN (if !userManualPause) --> Playing (auto-resume)
```

- **Manual pause override**: If the user pauses manually during or before an interruption, `AUDIOFOCUS_GAIN` never auto-resumes playback.
- **Headset / Bluetooth disconnect**: `ACTION_AUDIO_BECOMING_NOISY` maps to immediate pause.
