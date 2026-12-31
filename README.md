# Kivora Player

**Kivora Player** (`org.kivora.player`) is a cross-platform, offline-first, ad-free, telemetry-free media player built with **C++20**, **Qt 6 / Qt Quick (QML)**, and **libmpv**.

## Key Features

- **Hardware-accelerated video & audio playback** via `libmpv` (`vo=libmpv` OpenGL/RHI surface + native OS audio output)
- **Responsive controls**: remappable keyboard shortcuts, A-B repeat looping, playback speed, audio/subtitle track selection & delay, video geometry, and seek-preview thumbnails
- **Local media library**: folder scanning, SQLite-backed catalog, playlists, favorites, tags, watch history, and per-file preferences
- **Privacy by design**: zero telemetry, zero ads, zero background network calls by default; portable mode supported

## Downloads & Supported Platforms (v1.0.0)

Release page: https://github.com/hyyboyamaan/aurora-player/releases/tag/v1.0.0

| Platform | Architecture | Release Status | Package |
|---|---|---|---|
| **Windows 10 / 11** | `x64` (`x86_64`) | **Verified & Packaged** | `KivoraPlayer-Windows-x64.zip` ([v1.0.0 Release](https://github.com/hyyboyamaan/aurora-player/releases/tag/v1.0.0)) |
| **Linux** | `x64` (`x86_64`) | Source build supported; AppImage CI job pending | Build from source (`ci-linux`) |
| **macOS** | `arm64` (Apple Silicon) | CI packaging workflow ready; requires macOS runner + Apple signing secrets | Build from source (`ci-macos`) |
| **Android** | `arm64-v8a` | Blocked for playback release (`AURORA_BUILD_MPV=OFF` — no bundled Android `libmpv.so` + keystore) | — |

Verify downloads with `KivoraPlayer-v1.0.0-SHA256SUMS.txt`:

```powershell
# Windows PowerShell
Get-FileHash .\KivoraPlayer-Windows-x64.zip -Algorithm SHA256
```

## Installation (Windows x64 Portable)

1. Download `KivoraPlayer-Windows-x64.zip` and `KivoraPlayer-v1.0.0-SHA256SUMS.txt` from the [v1.0.0 Release](https://github.com/hyyboyamaan/aurora-player/releases/tag/v1.0.0).
2. Verify the SHA-256 checksum matches `KivoraPlayer-v1.0.0-SHA256SUMS.txt`.
3. Extract the archive to any folder (no installer or admin rights required).
4. Run `aurora_desktop.exe`.

## System Requirements

- **Windows**: Windows 10 / Windows 11 (64-bit `x86_64`), OpenGL-capable GPU driver
- **Linux**: 64-bit `x86_64` with Qt 6 (`Base`, `Declarative`, `Svg`, `OpenGL`) and `libmpv`
- **macOS**: Apple Silicon (`arm64`) with Qt 6 and `mpv` (via Homebrew)

## Known Limitations

- **Windows**: Portable ZIP is unsigned (Windows SmartScreen may prompt on first launch); Inno Setup `.exe` installer requires `iscc.exe` and an Authenticode certificate.
- **Linux**: No prebuilt AppImage is attached to `v1.0.0` yet; build from source using `cmake --preset ci-linux`.
- **macOS**: No `.dmg` is attached to `v1.0.0` yet; requires a macOS runner and Apple Developer ID / notarization credentials.
- **Android**: `android-arm64-release` builds with `AURORA_BUILD_MPV=OFF` (UI shell without `libmpv.so` playback) and is therefore withheld from `v1.0.0` binary distribution.

## Building from Source

### Windows (MSYS2 UCRT64) / Linux / macOS

```bash
cmake --preset dev-debug
cmake --build build/dev-debug -j 4
ctest --preset dev-debug --output-on-failure
```

For a Release build with strict warnings:

```bash
cmake --preset ci-windows -DAURORA_BUILD_UI=ON -DAURORA_BUILD_MPV=ON   # or ci-linux / ci-macos
cmake --build --preset ci-windows -j 4
ctest --preset ci-windows --output-on-failure
```

## Troubleshooting

- **Windows SmartScreen warning**: Click **More info** -> **Run anyway** after verifying `KivoraPlayer-v1.0.0-SHA256SUMS.txt`.
- **No video / black frame**: Update GPU drivers with OpenGL support; Kivora Player renders via `vo=libmpv` OpenGL/RHI.
- **Portable mode**: Create a `portable` marker or keep configuration alongside the extracted folder as supported by the app data directory settings.

## Documentation

- [User Guide & Keyboard Shortcuts](docs/user/SHORTCUTS.md)
- [Platform Support](docs/user/PLATFORM_SUPPORT.md)
- [Licensing & Third-Party Audit](docs/LICENSING.md)
- [Security Threat Model](docs/security/THREAT_MODEL.md)

## License

Kivora Player is licensed under the **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** — see [LICENSE](LICENSE).
