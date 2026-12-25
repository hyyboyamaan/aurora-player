# NAVIGATION.md — Codebase Intelligence & Navigation Atlas

**Purpose:** Fast architectural routing for Aurora Player (`420` tracked files, `727` indexed symbols). Consult this document and `docs/agent/cins.py` **before** running broad directory scans or reading multiple files.

---

## 1. CINS Commands (Zero-Dependency CLI)

Run from the repository root (`docs/agent/CODEBASE_INDEX.json` is the backing index):

```powershell
# Search files, symbols, subsystems, and purposes without scanning the filesystem
python docs/agent/cins.py query <term> [--subsystem <prefix>] [--limit 20]

# Inspect direct includes and every reverse dependent before modifying a header/interface
python docs/agent/cins.py impact <repo-relative-path>

# Incrementally re-index only added/modified/deleted tracked files (~75 ms no-op)
python docs/agent/cins.py update

# Verify CODEBASE_INDEX.json matches current git-tracked files (exit 0 = clean)
python docs/agent/cins.py verify
```

---

## 2. Architectural Layers & Hard Boundaries

```
Qt 6 / QML UI (src/ui/qml/, src/ui/bridge/, apps/desktop/, apps/android/)
   │  Rules: Theme.* tokens only (no raw colors/px); never #include <mpv/...>
   ▼
Application & Domain (src/app/, src/domain/)
   │  Rules: Pure C++20 in domain & app/playback; UI-thread marshaling via IDispatcher
   ▼
Playback Interface (src/playback/interface/)
   │  Rules: Pure virtual IPlaybackEngine; no mpv types or headers
   ▼
libmpv Adapter (src/playback/mpv/)
   │  Rules: ONLY directory allowed to #include <mpv/...> or call mpv_* APIs
   ▼
Platform & Persistence (src/platform/, src/app/storage/, src/persistence/)
```

---

## 3. Common Task Routing Table

| Domain / Feature | Primary Implementation Files | Primary Tests |
| --- | --- | --- |
| **Domain models & state machine** | `src/domain/playback/PlaybackStateMachine.cpp`, `src/domain/media/*`, `src/domain/queue/*`, `src/domain/playlist/*`, `src/domain/settings/*` | `tests/domain/test_*.cpp` (`domain.*`) |
| **Playback service & transport** | `src/app/playback/PlaybackService.cpp`, `SeekBarModel.cpp`, `AudioControlsModel.cpp`, `ResumePolicy.cpp` | `tests/app/test_playback_transport.cpp`, `test_seek.cpp`, `test_audio_controls.cpp`, `test_queue_playback.cpp` |
| **libmpv adapter & video surface** | `src/playback/mpv/MpvEngine.cpp`, `MpvEventMapper.cpp`, `MpvEventPump.cpp`, `MpvPropertyTable.cpp`, `MpvVideoRenderer.cpp` | `tests/playback/test_mpv_*.cpp` (`playback.mpv_*`) |
| **Desktop QML & ViewModels** | `src/ui/bridge/PlaybackViewModel.cpp`, `AppViewModel.cpp`, `ShortcutController.cpp`, `WindowGeometry.cpp`, `Theme.cpp`, `src/ui/qml/{Main,PlayerScreen,LibraryScreen,SettingsScreen}.qml` | `tests/ui/test_*.cpp` (`ui.*`) |
| **CLI & Single-Instance** | `src/app/CliParser.cpp`, `src/app/SingleInstanceGuard.cpp`, `src/app/qt/QtSingleInstanceChannel.cpp`, `apps/desktop/main.cpp` | `tests/app/test_cli.cpp` (`app.cli`), `tests/app/test_single_instance.cpp` (`app.single_instance`) |
| **Shortcuts & Actions** | `src/app/playback/ActionRegistry.cpp`, `src/ui/bridge/ShortcutController.cpp`, `docs/user/SHORTCUTS.md` | `tests/ui/test_shortcuts.cpp` (`ui.shortcuts`) |
| **Platform adapters (Win/Mac/Linux)** | `src/platform/WindowsShellIntegration.cpp`, `MacosBookmarks.cpp`, `src/platform/macos/MacosSecurityBookmarkBridge.mm`, `LinuxPortalAdapter.cpp` | `tests/platform/test_{win_paths,macos_bookmarks,linux_portals}.cpp` |
| **Android & Touch Gestures** | `apps/android/main.cpp`, `apps/android/android-package/src/org/example/aurora/*`, `src/platform/Android*.cpp`, `src/ui/bridge/GestureArbiter.cpp` | `tests/platform/test_android_*.cpp`, `tests/ui/test_gesture_arbiter.cpp` |
| **Packaging & CI** | `packaging/{windows,macos,linux}/*`, `.github/workflows/ci.yml`, `tools/scripts/*` | `policy.*` (`check_pins`, `check_contrast`, `lint_qml_tokens`), `tools/scripts/verify-action-pins.py` |

---

## 4. Critical Shared Interfaces (Check `impact` Before Editing)

- `src/playback/interface/include/aurora/playback/IPlaybackEngine.hpp`: Implemented by `MpvEngine` and `MockEngine`; changes affect `PlaybackService`, `AppComposition`, and `EngineContractTests.hpp`.
- `src/app/include/aurora/app/IPlaybackService.hpp`: Implemented by `PlaybackService` and `InMemoryAppFakes`; consumed by `PlaybackViewModel`, `SeekBarModel`, and 8+ UI test suites.
- `src/ui/bridge/include/aurora/ui/bridge/PlaybackViewModel.hpp`: Primary QML bridge exposed to `Main.qml` and `PlayerScreen.qml`.
- `src/app/include/aurora/app/concurrency/IDispatcher.hpp`: Thread-affinity boundary between `MpvEngine` pump/callbacks, `PlaybackService`, and Qt UI (`QtMainThreadDispatcher`, `ManualDispatcher`).

---

## 5. Key Execution & Data Flows

1. **Desktop Startup (`apps/desktop/main.cpp`)**:
   - Force OpenGL (`QQuickWindow::setGraphicsApi(OpenGL)`) -> `QGuiApplication` -> `CliParser::parse` -> `SingleInstanceGuard::acquireOrForward` (skipped for `--new-instance`, smoke, e2e) -> `AppComposition::createDefault()` -> `MpvEngine` + `PlaybackService` -> `PlaybackViewModel` + `ShortcutController` -> `QQmlApplicationEngine` loads `Main.qml` -> `WindowGeometryManager` restores geometry -> `applyStartupCli()` runs once `VideoSurface::videoReady()` is true.
2. **Playback Event Loop**:
   - `QTimer` (16 ms) calls `MpvEngine::pumpEvents()` -> `MpvEventMapper` translates `mpv_event` -> `PlaybackService` (under `std::mutex` + `EngineCallScope`) updates state/tracks/position -> `QtMainThreadDispatcher` marshals to `PlaybackViewModel` -> QML bindings update `PlayerScreen.qml`.

---

## 6. Agent Navigation Protocol

1. Read `docs/agent/NAVIGATION.md` (this file) first to identify the target subsystem and entry files.
2. Use `python docs/agent/cins.py query <term>` to locate exact files/symbols instead of recursive directory reads.
3. Run `python docs/agent/cins.py impact <file>` before modifying any header or interface.
4. Read only the relevant line ranges (`StartLine`/`EndLine`) of the located files.
5. After adding, removing, renaming, or modifying files, run `python docs/agent/cins.py update` and `python docs/agent/cins.py verify`.
