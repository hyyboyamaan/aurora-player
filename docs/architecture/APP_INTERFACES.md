# Application Service Interfaces — Aurora Player *(Provisional Codename)*

## Dependency Direction

```
Qt 6 / QML UI (src/ui/)
   └──► Application Interfaces (src/app/include/aurora/app/)
           └──► Domain Models (src/domain/)  [depends on nothing]

Implementations (injected via DI in Slice 026):
  - PlaybackServiceImpl -> IPlaybackService & IPlaybackEngine
  - SQLite Stores       -> IRecentMediaStore, ISettingsStore, IPlaylistStore
  - Platform Adapters   -> IFileOpener, IPlatformInfo
```

- **Strict rule**: Headers in `src/app/include/aurora/app/` depend **only** on `src/domain/` and the C++20 standard library — never on `src/playback/` engine headers, `libmpv`, or Qt UI headers.
- **Testability**: Every service interface has an in-memory fake in `tests/app/fakes/InMemoryAppFakes.hpp` for deterministic unit testing.
