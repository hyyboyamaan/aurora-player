# Aurora Player Developer Guide (Slice 147)

## 1. Platform Build Guides

- **Windows (MSYS2 UCRT64):** [BUILD_WINDOWS.md](BUILD_WINDOWS.md)
- **Linux:** [BUILD_LINUX.md](BUILD_LINUX.md) and [BUILD_LINUX_PACKAGES.md](BUILD_LINUX_PACKAGES.md)
- **macOS:** [BUILD_MACOS.md](BUILD_MACOS.md)
- **Android:** [BUILD_ANDROID.md](BUILD_ANDROID.md)
- **Quickstart & Doctor:** Run `python tools/scripts/doctor.py` (or `bash tools/scripts/doctor.sh`) to verify local toolchain readiness, or see [QUICKSTART.md](QUICKSTART.md).

## 2. Architecture & Module Map

- `src/domain/`: Pure C++20 domain models, state machine, errors, redacting logs, central input validators, memory budgets.
- `src/app/`: Application services, queue/playback orchestration, shortcuts (`ActionRegistry`), i18n (`LocalizationManager`), onboarding, activity policy, `EngineSupervisor`.
- `src/playback/interface/` & `src/playback/mpv/`: Engine abstraction (`PlaybackEngine`) and isolated `libmpv` adapter (only `src/playback/mpv/` may include `<mpv/...>`).
- `src/persistence/` & `src/catalog/`: SQLite persistence, library scanner, metadata, search, playlists, bookmarks.
- `src/plugins/`: Sandboxed plugin manifest validator, `PluginHost`, `CapabilityBroker`, `PluginManagerModel` (disabled by default; see [PLUGIN_SDK.md](PLUGIN_SDK.md)).
- `src/ui/{bridge,qml}/` & `apps/desktop/`: Qt 6 / QML UI using `Theme.*` tokens only.

## 3. Testing, Debugging & Profiling

- **Testing:** [TESTING.md](TESTING.md) (`ctest --preset dev-debug --output-on-failure`)
- **Static Analysis & Format:** [STATIC_ANALYSIS.md](STATIC_ANALYSIS.md) (`bash tools/scripts/check-all.sh`)
- **Fuzzing:** [FUZZING.md](FUZZING.md)
- **Profiling:** `python tools/benchmarks/run.py --all`
- **Logging:** [LOGGING.md](LOGGING.md) (redacted JSON-lines sink)

## 4. Contribution Workflow

1. Follow `AGENTS.md` architecture boundaries and `Conventional Commits` (`<type>(<scope>): <summary>`).
2. Add ADRs in `docs/decisions/` for architectural or dependency changes.
3. Run `tools/scripts/check-docs.py`, `check_boundaries.ps1`, `format-check.ps1`, `lint.ps1 -QmlOnly`, and `ctest` before pushing.
