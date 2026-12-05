# Aurora Player (Provisional Codename) Architecture

## Overview

Aurora Player (provisional codename) is structured as a strict layered C++20 / Qt 6 application with a single-purpose `libmpv` adapter boundary.

```mermaid
flowchart TD
    UI["Qt 6 / Qt Quick (QML) UI\nsrc/ui/"] --> APP["Application Layer (C++20)\nsrc/app/"]
    APP --> DOMAIN["Domain Layer (C++20)\nsrc/domain/"]
    APP --> PE["PlaybackEngine Interface\nsrc/playback/"]
    PE --> MPV["libmpv Adapter\nsrc/playback/mpv/"]
    APP --> PLAT["Platform Adapters\nsrc/platform/"]
    APP --> PERS["SQLite Persistence\nsrc/persistence/"]
```

## Directory Layout

| Directory | Layer | Allowed Dependencies |
|---|---|---|
| `src/ui/` | Qt 6 / QML UI | `src/app/` view models / controllers (via Qt meta-object / QML context). Never `mpv`. |
| `src/app/` | C++20 Application | `src/domain/`, `src/playback/` (interface only), `src/platform/`, `src/persistence/`. Never `mpv`. |
| `src/domain/` | C++20 Domain | C++20 standard library only (pure domain types & rules). Never `Qt` UI or `mpv`. |
| `src/playback/` | Playback Interface | `src/domain/`, C++20 stdlib. Defines `PlaybackEngine` interface & DTOs. Never `mpv`. |
| `src/playback/mpv/` | libmpv Adapter | `src/playback/`, `src/domain/`, `libmpv` (`<mpv/client.h>`, `<mpv/render_gl.h>`). |
| `src/platform/` | Platform Adapters | OS integration (file dialogs, media keys, power/inhibit, paths). Never `mpv`. |
| `src/persistence/` | SQLite Persistence | Local SQLite database (history, playlists, preferences). Never `mpv`. |
| `tests/` | Unit & Integration Tests | Mirrors `src/` modules. |
| `tools/scripts/` | Dev & CI Checks | Boundary checks, formatting, build helpers. |
| `docs/decisions/` | Architecture & ADRs | Design docs and Architecture Decision Records. |

## Architecture Decision Records (ADRs)

- [ADR-0009: Layered Architecture and libmpv Isolation](../decisions/0009-layered-architecture-and-mpv-isolation.md)
- [ADR-0010: Offline-First Privacy, Zero Telemetry, and SQLite Persistence](../decisions/0010-offline-privacy-and-persistence.md)

## Slice Roadmap (Provisional)

- **Slice 0**: Repository Bootstrap, Documentation, and Architectural Boundary Scaffold
- **Slice 1**: Core `PlaybackEngine` Interface & In-Memory/Mock Engine + Domain Media Types
- **Slice 2**: `libmpv` Adapter Implementation (`src/playback/mpv/`)
- **Slice 3**: SQLite Persistence Layer (`src/persistence/`)
- **Slice 4**: Qt 6 / Qt Quick (QML) Shell & Video Surface Integration (`src/ui/`, `src/app/`)
- **Slice 5**: Platform Adapters (Media Keys, Power Inhibit, OS Paths) (`src/platform/`)
