# Desktop Window Modes & Platform Support (Slice 164)

## 1. Window Modes

- **Normal:** Standard OS window frame with persisted geometry (`1280x720` default).
- **Borderless:** `Qt::FramelessWindowHint` keeping independent geometry.
- **Always-on-Top:** `Qt::WindowStaysOnTopHint` toggleable independently of mode.
- **Mini-Player:** Desktop picture-in-picture equivalent (`360x202` default, minimal chrome, persisted geometry). *Note: This is an app-managed floating window, not an OS-native PiP window.*

## 2. Platform Matrix

| Platform | Borderless | Always-on-Top | Mini-Player | Verification |
|---|---|---|---|---|
| **Windows** | Supported | Supported (`Qt::WindowStaysOnTopHint`) | Supported | Tested locally (`ui.window_modes`) |
| **Linux (X11)** | Supported | EWMH dependent | Supported | Untested on live X11 |
| **Linux (Wayland)** | Supported | **Unreliable / compositor-restricted** | Supported | Untested; Qt 6.12 documented limit |
| **macOS** | Supported | Supported | Supported | Untested (no macOS runner) |
