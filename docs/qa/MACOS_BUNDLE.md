# macOS `.app` Bundle & Gatekeeper Checklist (Slice 075)

- **Status**: `BLOCKED` (no Mac available on this Windows host; Gatekeeper and Finder/Dock launch require a real macOS machine).

| Check | Expected | Result |
|---|---|---|
| `macdeployqt` + `otool -L` | No absolute build paths in `Contents/MacOS/*` | `PENDING` (runs on GitHub `macos-14` CI) |
| Finder double-click / Dock drop (`QFileOpenEvent`) | Opens media via `PlaybackViewModel::openFile` | `BLOCKED` |
| Native menu bar (`Aurora`, `File`, `Playback`, `View`, `Window`, `Help`) | Standard `Cmd` shortcuts work | `BLOCKED` |
| Gatekeeper / clean Mac launch | Launches cleanly after signing/notarization (Slice 152) | `BLOCKED` |
