# Composition Root & Lifecycle — Aurora Player *(Provisional Codename)*

## 1. Constructor Injection Only

`aurora::app::composition::AppComposition` is the **single composition root** that wires abstract interfaces (`ILogger`, `IFileSystem`, `IClock`, `IPlatformInfo`, `IDispatcher`, `ISettingsStore`, `IPlaybackEngine`) to concrete implementations via plain constructor injection (`AppComposition::Dependencies`).

- **No service-locator singletons**: Global mutable state and `static` singletons are forbidden in `src/app/` (enforced by `scripts/check_boundaries.ps1`).
- **Test composition**: Tests construct `AppComposition` with in-memory fakes and `MockEngine` in one call (`createTestComposition(...)`).

## 2. Explicit Shutdown & Destruction Order

`AppComposition::shutdown()` (also invoked by `~AppComposition()`) tears down subsystems in strict reverse-dependency order:

1. **Stop playback & shut down engine** (`engine->stop()`, `engine->shutdown()`).
2. **Release engine** (`engine.reset()`).
3. **Release persistence & services** (`settingsStore`, `dispatcher`, `platformInfo`, `clock`, `fileSystem`).
4. **Release logger last** (`logger.reset()`).
