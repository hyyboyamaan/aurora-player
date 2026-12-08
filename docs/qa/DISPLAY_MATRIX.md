# Display & HiDPI Manual Test Matrix (Slice 054)

This checklist records manual verification across display scale factors, mixed-DPI multi-monitor setups, monitor hot-plug, and display sleep/wake. Automated headless geometry validation, physical-pixel sizing, and refresh-rate forwarding are covered by `ctest --preset dev-debug -R window_geometry` (`ui.window_geometry`).

## Automated Verification Baseline

- **Qt HiDPI Policy:** `Qt::HighDpiScaleFactorRoundingPolicy::PassThrough` (fractional scaling enabled; QML UI uses logical pixels, `VideoSurface` FBO renders at `logicalSize * effectiveDevicePixelRatio()` physical pixels).
- **Asset Audit:** All 14 UI icons in `src/ui/qml/assets/icons/*.svg` are vector `.svg` files (zero `.png`/`.jpg`/`.webp`/`.bmp` raster UI assets). `AuroraIcon.qml` scales `sourceSize` by `Screen.devicePixelRatio` so SVG rasterization stays crisp at 125%, 150%, and 200%.
- **Refresh Rate Limitation (`vo=libmpv`):** `PlaybackService::setDisplayRefreshRateHz` forwards `QScreen::refreshRate()` to libmpv via `display-fps-override`. Under `vo=libmpv` (OpenGL FBO render API embedded in Qt Quick), Qt Quick drives the swapchain/vsync via `QQuickWindow` on the active `QScreen`, so `display-fps-override` acts as a frame-pacing/interpolation hint to libmpv rather than hardware display mode-switching.

## Manual Matrix (Fill In On Target Hardware)

| Scenario | Scale / Setup | Expected Behavior | Status | Pass/Fail Evidence & Notes |
| --- | --- | --- | --- | --- |
| Primary 100% | 100% (`1.0x`) | Crisp SVG icons and text; video fills stage; no clipped controls | `[ ] PASS  [ ] FAIL` | _User to fill in on host display_ |
| Fractional 125% | 125% (`1.25x`) | Sharp icons/text without fractional blur; control bar spacing matches `Theme` tokens | `[ ] PASS  [ ] FAIL` | _User to fill in on host display_ |
| Fractional 150% | 150% (`1.5x`) | Sharp icons/text; video FBO renders at `1.5x` physical pixels | `[ ] PASS  [ ] FAIL` | _User to fill in on host display_ |
| Integer 200% | 200% (`2.0x`) | Sharp icons/text; `VideoSurface` renders at `2.0x` physical pixels | `[ ] PASS  [ ] FAIL` | _User to fill in on host display_ |
| Mixed-DPI Dual Monitor | e.g. 100% + 150%/200% | Dragging window across monitors updates scale cleanly, keeps playback running, updates `display-fps-override` | `[ ] PASS  [ ] FAIL  [ ] N/A` | _User to fill in if dual-monitor present_ |
| Monitor Hot-Plug / Unplug | Disconnect secondary display | Off-screen window repositions onto primary screen without losing playback | `[ ] PASS  [ ] FAIL  [ ] N/A` | _User to fill in if external monitor present_ |
| Display Sleep / Wake | Sleep display, then wake | OpenGL context loss triggers `notice.video.surface_lost_recovering` -> `notice.video.surface_recovered`; playback resumes | `[ ] PASS  [ ] FAIL` | _User to fill in on host display_ |
| Geometry Persistence | Resize/move/maximize, restart | Restores saved size, position, and maximized state when on-screen; clamps to primary if saved monitor is disconnected | `[ ] PASS  [ ] FAIL` | _Automated: `ui.window_geometry` passed_ |
