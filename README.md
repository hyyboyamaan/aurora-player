# Kivora Player

**Kivora Player** (`org.kivora.player`) is a cross-platform, offline-first, ad-free, telemetry-free media player built with **C++20**, **Qt 6 / Qt Quick (QML)**, and **libmpv**.

## Key Features

- **Hardware-accelerated video & audio playback** via `libmpv` (`vo=libmpv` OpenGL/RHI surface + native OS audio output)
- **Responsive controls**: remappable keyboard shortcuts, A-B repeat looping, playback speed, audio/subtitle track selection & delay, video geometry, and seek-preview thumbnails
- **Local media library**: folder scanning, SQLite-backed catalog, playlists, favorites, tags, watch history, and per-file preferences
- **Privacy by design**: zero telemetry, zero ads, zero background network calls by default; portable mode supported
- **Cross-platform targets**: Windows (`x64`), Linux, macOS (`arm64`), and Android (`arm64-v8a`)

## Building from Source (Windows MSYS2 UCRT64 / Linux / macOS)

```bash
cmake --preset dev-debug
cmake --build build/dev-debug -j 4
ctest --preset dev-debug --output-on-failure
```

## Documentation

- [User Guide & Keyboard Shortcuts](docs/user/SHORTCUTS.md)
- [Platform Support](docs/user/PLATFORM_SUPPORT.md)
- [Licensing & Third-Party Audit](docs/LICENSING.md)
- [Security Threat Model](docs/security/THREAT_MODEL.md)

## License

Kivora Player is licensed under the **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** — see [LICENSE](LICENSE).
