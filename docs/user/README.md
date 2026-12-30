# Aurora Player User Manual (Slice 146)

## 1. Install (Per Platform)

- **Windows:** Run the Inno Setup installer or extract the portable ZIP (`build/windows-staging` / release artifact).
- **macOS:** Open the `.dmg` / `Aurora.app` bundle (`docs/qa/MACOS_BUNDLE.md`).
- **Linux:** Install via AppImage, `.deb`, or Flatpak (`docs/qa/LINUX_PACKAGING.md`).
- **Android:** Install the signed `.apk`/`.aab` (`docs/qa/ANDROID_SMOKE.md`).

## 2. Quick Start

1. Launch Aurora Player (optional 3-step onboarding can be skipped at any time; opening media immediately starts playback).
2. Open a file (`Ctrl+O`), drag-and-drop media onto the window, or add a folder to your Library.
3. Control playback with [SHORTCUTS.md](SHORTCUTS.md), [INPUT.md](INPUT.md), or the [CLI.md](CLI.md).

## 3. Supported Formats (Qualified by Build)

Supported containers and codecs depend on the `libmpv` / `FFmpeg` build linked into your Aurora Player binary (inspect exact runtime capabilities in the Stats Overlay). Common formats verified in fixtures include MP4 (H.264/AAC), MKV (H.264/HEVC/AV1/VP9), WebM, FLAC, MP3, and `.srt`/`.ass`/`.vtt` subtitles.

## 4. Playback, Subtitles, Audio & Library

- **Playback Controls:** Play/pause, variable speed (`0.5x`–`2.0x`), A-B loop, chapters, fullscreen auto-hide overlay (`F`, `Esc`).
- **Subtitles:** External `.srt`/`.ass`/`.vtt` loading, delay (`Z`/`X`), scale/font styling; online subtitle search is **off by default**.
- **Audio:** Volume (`Up`/`Down`, up to 150% soft boost), mute (`M`), track switching (`A`), ReplayGain, 10-band equalizer, device selection.
- **Library & Queue:** Local folder scan, incremental rescan, search, bookmarks, playlists (`.m3u`/JSON), watch history.

## 5. Privacy, Data Locations & Uninstall

- **Offline & Telemetry-Free:** No ads, no analytics, no automatic network requests.
- **Where Data Lives:** See [DATA_LOCATIONS.md](DATA_LOCATIONS.md) and [DATA_FORMAT.md](DATA_FORMAT.md).
- **Uninstall & Data Removal:** Uninstalling removes application binaries; user library DB and settings in the profile directory are preserved unless you opt to delete user data during uninstall or remove the profile folder listed in `DATA_LOCATIONS.md`.

## 6. Troubleshooting Decision Tree

| Symptom | Check First | Next Step |
|---|---|---|
| **No video (audio plays)** | Check Stats Overlay codec & `hwdec` state | Switch hardware decode off (`hwdec=no`) in Settings |
| **No audio** | Check Mute (`M`), app volume, and selected audio device | Verify audio track (`A`) and OS output device |
| **Stutter / dropped frames** | Check Stats Overlay dropped-frame counter | Disable heavy shaders / high-DPI scaling load or switch `hwdec` |
| **Android file access denied** | Check Storage Access Framework (SAF) folder grant | Re-grant folder permission via the system picker |
| **Crash or open failure** | Use "Open diagnostics" for redacted local logs | Inspect `aurora-crash-report.txt` (paths/URLs redacted) |
