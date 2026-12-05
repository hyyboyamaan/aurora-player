# ADR-0001: Layered Architecture and libmpv Isolation

- **Status**: Accepted
- **Date**: 2026-12-05

## Context

Media players frequently couple UI code directly to decoder/renderer APIs (`libmpv`), making unit testing, platform portability, and engine upgrades brittle.

## Decision

1. Aurora Player (provisional codename) enforces a strict layered architecture:
   - `src/ui/` (Qt 6 / Qt Quick QML)
   - `src/app/` (C++20 application orchestration)
   - `src/domain/` (pure C++20 domain models and invariants)
   - `src/playback/` (`PlaybackEngine` abstract interface and value types)
   - `src/playback/mpv/` (sole adapter allowed to include `mpv/*.h` and call `mpv_*` APIs)
   - `src/platform/` (OS-specific adapters)
   - `src/persistence/` (SQLite storage)
2. Boundary compliance is verified automatically by `scripts/check_boundaries.ps1`.
3. Rust is permitted only in isolated services when a slice explicitly calls for it.

## Consequences

- Domain and application logic can be compiled and unit-tested headlessly without Qt UI or `libmpv` installed.
- Any attempt to include `mpv` headers outside `src/playback/mpv/` fails the boundary check.
