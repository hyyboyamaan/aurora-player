# Aurora Player *(Provisional Codename)*

> **Codename Disclaimer**: "Aurora Player" is a **provisional engineering codename** only (see [`docs/IDENTITY.md`](docs/IDENTITY.md)).
> **Project Status**: Phase 0 — Framing & Repository Bootstrap · **Build Status**: *Pending CI setup*

An open-source, ad-free, telemetry-free, offline-first cross-platform media player built with **Qt 6 / Qt Quick (QML)**, **C++20**, **libmpv**, and **SQLite**.

## Documentation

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
powershell -ExecutionPolicy Bypass -File scripts/check_boundaries.ps1
```
