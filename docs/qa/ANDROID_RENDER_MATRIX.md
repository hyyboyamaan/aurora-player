# Android Rendering & Surface Matrix (Slice 069)

- **Unit Tests**: `platform.android_surface` passed (`65/65` CTest).
- **HDR**: Unsupported in Slice 069 (SDR only; HDR deferred to Slice 102).

| Device / API / GPU | BG/FG Cycles | Rotations | `Surface.setFrameRate` | HDR/SDR | Result |
|---|---|---|---|---|---|
| Samsung `SM-E156B` (Android 16 / API 36, `arm64-v8a`) | 15/15 passed (PID `29006` intact) | 16/16 passed (PID `29006` intact) | API 36 supported (hooked in `AndroidSurfaceController`) | SDR only | `MET` (shell; 200-cycle + video playback pending `libmpv.so`) |
