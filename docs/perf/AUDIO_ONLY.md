# Audio-Only Mode (Slice 175)

- **mpv 0.42 Property:** `vid=no` disables video track decoding; `vid=auto` re-enables video decoding at the preserved playback position.
- **Render Gate:** When `audioOnly == true`, `renderSurfaceActive == false` and `0` video frames are rendered.
- **Android Background Policy:** Automatically switches video playback to `audioOnly` when backgrounded (tested via mock lifecycle in `playback.audio_only`; live Android device verification remains **BLOCKED** until device testing).
