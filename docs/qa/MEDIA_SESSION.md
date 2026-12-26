# Desktop OS Media Controls QA Checklist (Slice 082)

## Privacy Default

- `DesktopMediaSessionController::kDefaultExposeMetadata` defaults to `false` so sensitive media titles/artists are redacted (`"Aurora Player"`) unless the user explicitly enables OS metadata exposure in settings.

## Per-OS Manual Verification Matrix

| OS / Integration | Scenario | Expected Behavior | Status |
| --- | --- | --- | --- |
| Windows (SMTC) | Play/Pause/Next/Prev hardware media keys & Windows volume flyout | Controls playback; clears metadata on Stop | `BLOCKED` (manual desktop session) |
| macOS (`MPNowPlayingInfoCenter` / `MPRemoteCommandCenter`) | Now Playing widget + media keys | Displays metadata when enabled; responds to commands | `BLOCKED` (no physical Mac runner) |
| Linux (`org.mpris.MediaPlayer2` D-Bus) | `playerctl` / GNOME/KDE media applet + sandbox D-Bus | Seek, metadata, and playback status sync cleanly | `BLOCKED` (headless CI without D-Bus session) |
| Fake adapter (`platform.desktop_media_session`) | State-change-only publish, Stop clear, privacy toggle, remote commands | `ctest -R media_session` passes | Automated |
