# Architecture Overview — Aurora Player *(Provisional Codename)*

## 1. Architectural Layers (8-Layer Model)

Aurora Player *(provisional codename)* follows a strict dependency-inversion architecture. High-level policy and UI never depend on concrete media backends, OS APIs, or database drivers.

> [!NOTE]
> The real repository tree (`src/app/{composition,concurrency,include,playback,qt,storage}/`, `src/domain/*`, `src/playback/{interface,mpv}/`, `src/ui/{bridge,qml}/`, `apps/desktop/`, `tools/{fixtures,scripts}/`) is authoritative; blueprint paths in slice prompts are a guide only, and all new slice files go into the existing directories.

| # | Layer | Location | Responsibility | Forbidden Dependencies |
|---|---|---|---|---|
| 1 | **UI / Presentation** | `src/ui/{bridge,qml}/`, `apps/desktop/` | Qt 6 / Qt Quick (QML) views, desktop entry point, OSD controls, keyboard/mouse bindings. | `libmpv` (`mpv/*`), `sqlite3`, direct OS APIs, `src/playback/mpv/`, `src/persistence/`. |
| 2 | **Application** | `src/app/{composition,concurrency,include,playback,qt,storage}/` | C++20 view models, controllers, use-case orchestration, thread marshaling to UI. | `libmpv` (`mpv/*`), `sqlite3` internals, raw OS handles. |
| 3 | **Domain** | `src/domain/{errors,include,logging,media,playback,playlist,queue,settings}/` | Pure C++20 media entities, playback state, queue rules, invariants. | Qt UI/QML, `libmpv` (`mpv/*`), `sqlite3`, OS/platform headers, network I/O. |
| 4 | **Playback Interface** | `src/playback/interface/` | Pure C++20 `PlaybackEngine` abstract interface, track/event DTOs, error codes. | `libmpv` (`mpv/*`), Qt UI/QML, `src/persistence/`, `src/platform/`. |
| 5 | **libmpv Adapter** | `src/playback/mpv/` | Sole module permitted to include `<mpv/...>` and call `mpv_*` APIs; adapts `libmpv` to `PlaybackEngine`. | Direct UI/QML types, `src/persistence/`, `src/app/`. |
| 6 | **Platform Adapters** | `src/platform/` | OS integration behind interfaces (native file dialogs, media keys, power/sleep inhibit, standard paths). | `libmpv` (`mpv/*`), QML views, `src/persistence/`. |
| 7 | **SQLite Persistence** | `src/persistence/` | Local SQLite repositories for preferences, playlists, recent items, and resume positions. | `libmpv` (`mpv/*`), Qt UI/QML, `src/playback/`. |
| 8 | **Isolated Services / Extensions** | *(future, per-slice)* | Optional out-of-process Rust workers or sandboxed plugin hosts when explicitly required by a slice. | Direct access to UI state, `libmpv` handle, or unguarded host filesystem. |

## 2. Dependency Direction

No arrow ever points from **UI** or **Domain** to `libmpv`. Concrete adapters depend inward on pure C++20 interfaces.

```mermaid
flowchart TD
    UI["1. UI / Presentation (Qt 6 QML)\nsrc/ui/"] --> APP["2. Application (C++20)\nsrc/app/"]
    APP --> DOMAIN["3. Domain (Pure C++20)\nsrc/domain/"]
    APP --> PE["4. PlaybackEngine Interface\nsrc/playback/"]
    APP --> PLAT_IF["Platform & Persistence Interfaces\nsrc/platform/, src/persistence/"]
    PE --> DOMAIN

    MPV["5. libmpv Adapter\nsrc/playback/mpv/"] -.->|implements| PE
    PLAT["6. Platform Adapters\nsrc/platform/"] -.->|implements| PLAT_IF
    PERS["7. SQLite Persistence\nsrc/persistence/"] -.->|implements| PLAT_IF
    EXT["8. Isolated Services (Future)\nRust / Plugin Host"] -.->|IPC / Interface| APP
```

## 3. Thread Ownership

| Component | Owning Thread | Notes & Open Questions (Slice 023) |
|---|---|---|
| **QML / UI Scene Graph** | Qt Main (GUI) Thread + Qt Quick Render Thread | All QML property updates and signals arrive on the Qt Main Thread. |
| **PlaybackEngine Handle** | Application / Engine Control Contract | Callers invoke `PlaybackEngine` methods from the Application layer; internal locking/queueing contract **open for Slice 023**. |
| **mpv Event Loop** | Dedicated Adapter Event Thread (`src/playback/mpv/`) | Polls `mpv_wait_event` and translates events to `PlaybackEngine` callbacks; wakeup & render-thread handoff **open for Slice 023**. |
| **SQLite Connections** | Dedicated Persistence Worker / Serialized Queue | Never block the Qt Main Thread on disk I/O; WAL mode & connection-affinity rules **open for Slice 023**. |
| **Worker Pools** | Background Thread Pool | Async playlist parsing, file probing, and non-UI I/O; results marshaled back to Application layer. |

## 4. Process & Platform-Adapter Boundaries

- **Process Boundaries**:
  - **MVP**: Single OS process hosting UI, Application/Domain, `PlaybackEngine` (`libmpv` adapter), Platform Adapters, and SQLite Persistence.
  - **Post-MVP / Future**: Untrusted media/metadata parsers, isolated Rust helper services, or third-party plugins run in separate OS processes communicating over bounded IPC channels so crashes or memory issues cannot take down the player process.
- **Platform-Adapter Boundaries**:
  - All `#ifdef _WIN32`, `__APPLE__`, `__linux__`, and `__ANDROID__` conditionals for OS services (media keys, screensaver/power inhibit, native dialogs, standard data directories) are isolated inside `src/platform/` behind platform-neutral C++20 interfaces.

## 5. Forbidden Includes Table (CI-Enforceable)

| Header / API Pattern | Allowed Directories | Forbidden Directories | Enforcement |
|---|---|---|---|
| `<mpv/client.h>`, `<mpv/render_gl.h>`, `mpv_*(` | `src/playback/mpv/` **ONLY** | `src/ui/`, `src/app/`, `src/domain/`, `src/playback/interface/`, `src/platform/`, `src/persistence/` | `tools/scripts/check_boundaries.ps1` + CI |
| `<QtQuick/*>`, `<QQuickItem>`, `<QWidget*>` | `src/ui/`, `src/app/` (Qt bridge only) | `src/domain/`, `src/playback/`, `src/playback/mpv/`, `src/persistence/` | CI include check |
| `<sqlite3.h>` | `src/persistence/` **ONLY** | `src/ui/`, `src/app/`, `src/domain/`, `src/playback/`, `src/platform/` | CI include check |
| `<windows.h>`, `<CoreFoundation/*>`, `<dbus/*>`, `<jni.h>` | `src/platform/` (and `src/playback/mpv/` only if required by `mpv_render`) | `src/ui/`, `src/domain/`, `src/playback/` (root), `src/persistence/` | CI include check |

## 6. Explicit Extension Points

1. **Second Playback Engine**: A non-`libmpv` backend (e.g., GStreamer, FFmpeg-direct, or a deterministic headless test engine) can be added by implementing `aurora::playback::PlaybackEngine` without touching `src/ui/` or `src/domain/`.
2. **Isolated Rust Worker**: CPU/memory-unsafe parsing or auxiliary indexing/network helpers can be introduced as an isolated Rust service behind an application-layer IPC/FFI boundary when explicitly authorized by a slice.
3. **Plugin Host**: Future user scripts or extensions attach through a sandboxed plugin host interface in the Application/Extension layer, with zero direct access to raw `mpv_handle*` pointers or unguarded user credentials.
