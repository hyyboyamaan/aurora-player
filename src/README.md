# src/

- **Purpose**: Core C++20 and Qt 6 source modules (`app/`, `domain/`, `playback/`, `playback/mpv/`, `platform/`, `persistence/`, `ui/`).
- **Allowed Dependencies**: Strict inward dependency direction per `docs/architecture/OVERVIEW.md`; only `src/playback/mpv/` may include `<mpv/...>` or call `mpv_*` APIs.
- **Owner Role**: Core Architecture & Module Maintainers.
