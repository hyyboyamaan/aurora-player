# Aurora Player *(Provisional Codename)*

> **Codename Disclaimer**: "Aurora Player" is a **provisional engineering codename** only (see [`docs/IDENTITY.md`](docs/IDENTITY.md)).
> **Project Status**: Early Alpha (Phase 2 — First Playable Vertical Slice; **developer preview only, not for end users**)
>
> [![CI](https://github.com/hyyboyamaan/aurora-player/actions/workflows/ci.yml/badge.svg)](https://github.com/hyyboyamaan/aurora-player/actions/workflows/ci.yml)

An open-source, ad-free, telemetry-free, offline-first cross-platform media player built with **Qt 6 / Qt Quick (QML)**, **C++20**, **libmpv**, and **SQLite**.

### Current Alpha Scope (Honest Status)
- **What works**: Local file playback via `libmpv` + OpenGL `VideoSurface`, Open File dialog & CLI file path argument, Play/Pause, seek bar with elapsed/total time, volume slider, mute toggle, and inline error banner (`docs/contributor/QUICKSTART.md`).
- **What does not exist yet**: No end-user installer/packaging, no Android target, no media library browser implementation, and no settings screen implementation.

## Documentation

- [Developer Quickstart](docs/contributor/QUICKSTART.md)

- [Product Charter](docs/PRODUCT_CHARTER.md)
- [Project Identity & Naming Rules](docs/IDENTITY.md)
- [Licensing Strategy & Audit (Pending)](docs/LICENSING.md)
- [Architecture Overview](docs/architecture/OVERVIEW.md)
- [Architecture Decision Records (ADRs)](docs/decisions/README.md)

## Architecture Summary

```
Qt 6 / Qt Quick (QML) UI  (src/ui/)
        │
        ▼
C++20 Application & Domain Layer  (src/app/, src/domain/)
        │
        ▼
PlaybackEngine Interface  (src/playback/)
        │
        ▼
libmpv Adapter  (src/playback/mpv/)
        │
        ├──► Platform Adapters  (src/platform/)
        └──► SQLite Persistence  (src/persistence/)
```

- **Strict `libmpv` isolation**: Only `src/playback/mpv/` may include `libmpv` headers or call `mpv_*` APIs.
- **Offline & private by default**: Zero ads, zero telemetry, full local playback offline.

## Build & Test

Configure, build, and run unit tests (requires CMake >= 3.24, Ninja, and a C++20 compiler):

```sh
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build --output-on-failure
```

Key CMake options:
- `AURORA_BUILD_TESTS` (default `ON`)
- `AURORA_WARNINGS_AS_ERRORS` (default `OFF`, `ON` in CI)
- `AURORA_ENABLE_ANDROID` (default `OFF`)
- `AURORA_ENABLE_RUST` (default `OFF`)

## Boundary Check

```powershell
powershell -ExecutionPolicy Bypass -File tools/scripts/check_boundaries.ps1
```

## Formatting & Static Analysis

```sh
# Bash / macOS / Linux
./tools/scripts/format-check.sh
./tools/scripts/lint.sh build/dev-debug
```

```powershell
# PowerShell / Windows
powershell -ExecutionPolicy Bypass -File tools/scripts/format-check.ps1
powershell -ExecutionPolicy Bypass -File tools/scripts/lint.ps1 -BuildDir build/dev-debug
```

*Note: `qmlformat`/`qmllint` skip gracefully when Qt 6 is not yet installed; `rustfmt`/`clippy` run only when a `Cargo.toml` workspace exists.*
