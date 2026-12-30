# FAILED.md — Permanent Failure Database & Anti-Regression Memory

Use this file to avoid repeating historical mistakes, regressions, environment pitfalls, and false alarms. Read relevant entries before modifying playback, rendering, QML, or CI code. Never delete resolved entries; append new occurrences to existing IDs when a known failure recurs.

---

### F-001 — `PlaybackService::selectTrack` failed on real `libmpv` per-kind track IDs

**Date:** 2026-12-06

**Related slice:** 044 (affecting 038)

**Category:** Runtime

**Severity:** High

**Status:** Resolved

**Problem:**

`PlaybackService::selectTrack(TrackKind, trackId)` failed with `track_wrong_kind` against real `libmpv` streams even when valid audio/subtitle IDs were passed.

**Symptoms and Evidence:**

- Observed during Slice 044 integration testing (`playback.mpv_integration` against `multi_track.mkv`).
- `libmpv` assigns per-kind 1-based IDs (`vid=1`, `aid=1`, `sid=1`), whereas `MockEngine` tests had used globally unique IDs (`1, 2, 10`).
- Resolved in commit `f509534` (referenced in `docs/contributor/HANDOFF.md:46`).

**Root Cause:**

`PlaybackService::selectTrack` searched `tracks_` by `t.id == *trackId` alone instead of matching `(t.id == *trackId && t.kind == kind)` first.

**Failed Approach:**

Assuming track IDs are globally unique across `Video`, `Audio`, and `Subtitle` kinds.

**Correct Resolution:**

Match `(t.id == *trackId && t.kind == kind)` first before checking whether the ID exists on another kind to report `track_wrong_kind`.

**Prevention Rule:**

Never assume `TrackInfo::id` is globally unique across track kinds; always key track lookups by `(TrackKind, id)`.

**Verification:**

`playback.mpv_integration` (`multitrack_mkv_live_aid_sid_vid`) passes against real `libmpv`.

---

### F-002 — `playback.mpv_integration` and `playback.mpv_contract` failures under Linux ASan+UBSan

**Date:** 2026-12-07 to 2026-12-08

**Related slice:** 044, 052

**Category:** Testing

**Severity:** High

**Status:** Resolved *(ASan Linux CI confirmation on `2b2ceaf`/`df3da06` not re-queried locally; Windows cannot run ASan preset)*

**Problem:**

Two real-`libmpv` tests passed 20/20 on Windows `dev-debug` but failed intermittently/deterministically under Linux CI `asan`:
1. `playback.mpv_integration` (`tests/playback/test_mpv_integration.cpp:333`): timed out or hit `error.playback.open_failed` on `Ended -> Playing` seek / AV1 step.
2. `playback.mpv_contract` (`tests/playback/contract/EngineContractTests.hpp:157`): `REQUIRE(listener.stateTransitions().back() == PlaybackState::Playing)` observed `Paused (1)` instead of `Playing (2)`.

**Symptoms and Evidence:**

- Commits `b3fa72b`, `718c6fe`, `061f148`, `72ef933`.
- `EngineContractTests.hpp:157`: reading `stateTransitions().back()` immediately without waiting for the asynchronous `Loading -> Playing` transition under slower ASan execution.

**Root Cause:**

1. Under `asan`, software decoding and event delivery take longer than the unscaled `10s` wait budget, and seeking from `Ended` reloads the file (`Loading -> Playing`) asynchronously.
2. `EngineContractTests.hpp:157` read `stateTransitions().back()` without waiting for `PlaybackState::Playing` to arrive.

**Failed Approach:**

Initially suspected ASan runner slowness alone before adding `mpv_error_raw` and per-step timeout diagnostics (`b3fa72b`, `718c6fe`, `061f148`); also avoided weakening `.back() == Playing` to `contains(Playing)`.

**Correct Resolution:**

- Added sanitizer-aware compile-time wait multiplier (`3x` ASan/UBSan, `2x` TSan, capped at `30_000 ms`) with `playback.mpv_wait_fault_injection` proving bounded fast-fail (`b3fa72b`).
- Fixed `MpvEngine` / contract seek-from-`Ended` wait for `Loading -> Playing` (`72ef933`).

**Prevention Rule:**

Never assert `stateTransitions().back()` immediately after an async engine operation; always wait with a bounded, sanitizer-scaled predicate, and never weaken failure assertions instead of fixing the race.

**Verification:**

`playback.mpv_contract`, `playback.mpv_contract_fault_injection`, `playback.mpv_integration`, and `playback.mpv_wait_fault_injection` all pass on `dev-debug` (`ctest --preset dev-debug`, `51/51` on `2026-12-23`).

---

### F-003 — `VideoSurface` rendered video upside down in Qt Quick

**Date:** 2026-12-07

**Related slice:** 042, 045

**Category:** Runtime

**Severity:** High

**Status:** Resolved

**Problem:**

Video frames rendered inside `VideoSurface` (`QQuickFramebufferObject`) appeared vertically flipped on screen.

**Symptoms and Evidence:**

- Observed visually after Slice 042/045.
- Fixed in `2e326ad` (`fix(ui): disable mirrorVertically on VideoSurface FBO so video renders right-side up`) and regression-tested in `ecae419`.

**Root Cause:**

`QQuickFramebufferObject` defaults to `mirrorVertically() == true` in Qt Quick, which inverted the FBO texture that `libmpv`'s OpenGL render API already produced in the expected orientation.

**Failed Approach:**

Assuming `QQuickFramebufferObject`'s default `mirrorVertically` matches `mpv_render_context` coordinates without pixel-level asymmetric pattern verification.

**Correct Resolution:**

Explicitly call `setMirrorVertically(false)` in `VideoSurface::VideoSurface` (`src/ui/bridge/VideoSurface.cpp`) and verify orientation using an asymmetric `testsrc2` pattern in `ecae419`.

**Prevention Rule:**

Keep `setMirrorVertically(false)` on `VideoSurface`, and whenever user flip/rotation transforms are added (e.g., Slice 163), verify all corner orientations with an asymmetric test pattern.

**Verification:**

`ui.render_smoke` passes (`dev-debug`, `51/51` run on `2026-12-23`).

---

### F-004 — `ui.render_smoke` timed/sleep-based flakiness

**Date:** 2026-12-07

**Related slice:** 042, 045

**Category:** Testing

**Severity:** Medium

**Status:** Resolved

**Problem:**

`ui.render_smoke` was sensitive to fixed timing sleeps when waiting for rendered video frames.

**Symptoms and Evidence:**

- Commits `3a8e120` (`test(ui): make ui.render_smoke event-driven on rendered frames`) and `b18b919`.

**Root Cause:**

Relying on fixed wall-clock sleeps instead of `VideoSurface::renderedFrameCount()` / signal-driven predicates.

**Failed Approach:**

Fixed sleep delays before sampling rendered FBO pixels.

**Correct Resolution:**

Drive `ui.render_smoke` and `ui.render_stress` (`8ffd5ca`) via rendered-frame counters and event-driven predicates with a hard timeout ceiling.

**Prevention Rule:**

Never use arbitrary `sleep()` delays in playback or render tests; synchronize on rendered frame counts, signals, or `PlaybackScenario::waitUntil` predicates.

**Verification:**

`ui.render_smoke` and `ui.render_stress` pass on Windows `dev-debug` (`2026-12-23`).

---

### F-005 — Linux CI `libmpv` Lua-disabled `ytdl` init error & TSan third-party suppressions

**Date:** 2026-12-06

**Related slice:** 030–034, 042

**Category:** Integration

**Severity:** High

**Status:** Resolved

**Problem:**

Linux CI builds `libmpv v0.42.0` without Lua, causing `ytdl` option errors during `MpvEngine` initialization, and TSan reported third-party data races inside `Qt QQmlThread`, `libQt6Core`, and `ffmpeg`.

**Symptoms and Evidence:**

- Commits `87ddfbc` (`fix(mpv): expose initError diagnostics and handle missing ytdl option when Lua is disabled`), `e0d2b53`, `6139967`.

**Root Cause:**

1. `MpvEngine` assumed `ytdl` option always exists in `libmpv`, which is absent when Lua is disabled.
2. External libraries (`Qt6`, `ffmpeg`) contain internal thread primitives flagged by TSan.

**Failed Approach:**

Assuming Windows MSYS2 `libmpv` options match the headless Linux CI `libmpv` build.

**Correct Resolution:**

Handle missing `ytdl` option gracefully in `MpvEngine` (`87ddfbc`), expose `initError` diagnostics, and apply narrow TSan suppressions solely for third-party Qt/FFmpeg libraries (`e0d2b53`, `6139967`).

**Prevention Rule:**

Check mpv 0.42 option/property availability at runtime with capability flags rather than assuming Lua or optional modules are compiled in on Linux CI.

**Verification:**

Covered by `playback.mpv_lifecycle` and `playback.mpv_contract` (`51/51` pass on `dev-debug`; Linux CI workflow `.github/workflows/ci.yml` defines `asan` and `tsan` jobs).

---

### F-006 — Headless `offscreen` OpenGL unavailability & simulated-only surface-loss recovery

**Date:** 2026-12-06

**Related slice:** 043, 054

**Category:** Testing

**Severity:** Medium

**Status:** Workaround

**Problem:**

`QT_QPA_PLATFORM=offscreen` on Windows lacks `opengl32sw.dll`, and headless Linux CI has no interactive GPU/display session, so real OpenGL FBO rendering and real GPU-reset / display-sleep `sceneGraphInvalidated` events cannot execute in headless CI.

**Symptoms and Evidence:**

- Documented in `docs/contributor/HANDOFF.md:101`, `1ed4af5`, and `acdc0fc`.
- Real GPU context loss recovery is tested only via `FakeVideoRenderer` (`ui.render_lifecycle`), while real windowed GL tests (`ui.render_smoke`, `ui.render_stress`, `ui.e2e_smoke`, and `ui.window_geometry`'s GL path) require `needs-hw;interactive-session-only`.

**Root Cause:**

Platform/CI environment limitation (`offscreen` QPA plugin has no hardware OpenGL context).

**Failed Approach:**

Running OpenGL FBO render tests unconditionally in headless Linux CI.

**Correct Resolution:**

Tag real-window/GL tests with `LABELS "needs-hw;interactive-session-only"` (excluded in Linux CI via `-LE needs-hw`), keep headless UI tests on `QT_QPA_PLATFORM=offscreen`, and document manual hardware checks in `docs/qa/DISPLAY_MATRIX.md`.

**Prevention Rule:**

Every new test requiring a real OpenGL context or physical display must carry `needs-hw;interactive-session-only` or skip cleanly under `offscreen`; never mark simulated recovery as hardware-verified.

**Verification:**

`ui.render_smoke`, `ui.render_stress`, `ui.e2e_smoke`, and `ui.window_geometry` all pass on Windows `dev-debug` (`2026-12-23`).

---

### F-007 — `MockEngine::emit` macro collision with Qt `emit` & `std::recursive_mutex` hazard

**Date:** 2026-12-05 to 2026-12-06

**Related slice:** 020, 036

**Category:** Architecture

**Severity:** Medium

**Status:** Resolved *(macro collision workaround active; rename queued)*

**Problem:**

1. `MockEngine::emit()` initially captured raw `IEngineEventListener*` in queued `ManualDispatcher` lambdas, causing a use-after-free segfault when `PlaybackService` was destroyed before `pumpAll()`.
2. `MockEngine::emit(...)` collides with Qt's `emit` macro when Qt headers are included before `MockEngine.hpp`.

**Symptoms and Evidence:**

- `docs/contributor/HANDOFF.md:67-68`, commits `594687d`, `89f636d`.
- `tests/ui/test_viewmodel.cpp` uses `// clang-format off` include ordering to avoid Qt `emit` macro expansion on `MockEngine::emit`.

**Root Cause:**

Raw pointer capture across async dispatcher queues + method named `emit` in a codebase that also compiles Qt QObject tests.

**Failed Approach:**

Using `std::recursive_mutex` and raw listener pointers for synchronous event delivery.

**Correct Resolution:**

Switched to `std::shared_ptr<ListenerState>` + plain `std::mutex` + async `IDispatcher` delivery (`594687d`). Method rename `MockEngine::emit` -> `emitEvent` remains queued as a small cleanup.

**Prevention Rule:**

Never capture raw `this` or raw listener pointers in async `IDispatcher` lambdas (use `shared_ptr`/`weak_ptr` or `QPointer`); avoid naming C++ methods `emit`, `signals`, or `slots`.

**Verification:**

`app.seek`, `playback.engine_contract`, and `ui.viewmodel` pass (`2026-12-23`).

---

### F-008 — `ui.e2e_smoke` false-failing on benign stderr / env-var bypass & `format-check` CI failures

**Date:** 2026-12-08

**Related slice:** 054 / CI hygiene

**Category:** Testing

**Severity:** Low

**Status:** Resolved

**Problem:**

`ui.e2e_smoke` previously failed on non-fatal stderr warnings and had an env-var test bypass, and `format-check` failed in CI on formatting drift.

**Symptoms and Evidence:**

- Commits `599c46c` (`chore(ci): fail e2e_smoke only on real stderr errors; run actionlint in policy job`) and `df3da06` (`chore(ci): clean up format-check red and remove env-var test bypass from e2e-smoke`).

**Root Cause:**

Overly broad stderr string matching in `e2e-smoke.ps1` and unformatted edits pushed before running `format-check`.

**Failed Approach:**

Relying on env-var bypasses instead of fixing test hygiene.

**Correct Resolution:**

Tightened `e2e-smoke.ps1` to fail only on real errors, removed env-var test bypass, and ran `clang-format` / `qmlformat` across affected files.

**Prevention Rule:**

Always run `format-check.ps1` and `lint.ps1 -QmlOnly` locally before committing/pushing, and never add env-var test bypasses to mask CI failures.

**Verification:**

`ui.e2e_smoke` (`51/51` CTest) and `format-check.ps1` (`exit 0`) passed on `2026-12-23`.


---

### F-009 — `mpv 0.42` Rejects `ao="auto"` as Unknown Driver (Silent Video Playback)

**Date:** `2026-12-30`
**Related slice:** `180` (Post-implementation audit)
**Category:** Runtime / Audio
**Severity:** High
**Status:** Resolved (Slice `180`)

**Problem:**
`apps/desktop/main.cpp` passed `.ao = "auto"` to `MpvEngineConfig`, and `MpvEngine.cpp` forwarded `mpv_set_option_string(..., "ao", "auto")`. On mpv 0.42, `"auto"` is not a valid AO driver (`mpv --ao=help` lists `wasapi`, `null`, `pcm` on Windows); mpv logged `Audio output auto not found!` and fell back to `Audio: no audio`.

**Prevention Rule:**
Omit `--ao` (or pass empty string `""`) when automatic OS audio-output probing is desired; only pass explicit driver names (`"null"`, `"wasapi"`, `"audiotrack,opensles,null"`).

---

### F-010 — `StackView.replace()` Destroys `VideoSurface` & Re-Triggers Tab Animations

**Date:** `2026-12-30`
**Related slice:** `181` (Post-implementation audit)
**Category:** Architecture / UI
**Severity:** High
**Status:** Open (pending Slice `181`)

**Problem:**
`Main.qml` used `StackView.replace(...)` on every tab click without an active-tab guard, destroying `PlayerScreen` and its `VideoSurfaceRenderer` OpenGL context when switching to `SettingsScreen`, and re-running slide animations when clicking the active tab.

**Prevention Rule:**
Keep `PlayerScreen` and `VideoSurface` alive in a persistent `StackLayout` and short-circuit repeated clicks on the currently active tab.

---

### F-011 — Unwired Desktop Models (`LibraryListModel`, `ShortcutController`, `SeekPreviewModel`) & Sticky Button Focus

**Date:** `2026-12-30`
**Related slice:** `182`, `184`, `185`, `186`, `187` (Post-implementation audit)
**Category:** Integration / UI
**Severity:** High
**Status:** Open (pending Slices `182`–`187`)

**Problem:**
1. `AuroraButton` / `AuroraIconButton` called `forceActiveFocus()` on mouse click and painted `Theme.focusRing` on `activeFocus`, leaving sticky borders.
2. `AuroraMenu` opened without closing sibling menus or dismissing on outside click.
3. `apps/desktop/main.cpp` and `Main.qml` did not wire `LibraryListModel`, `ShortcutController` -> `SettingsScreen`, `SeekPreviewPopup` -> `SeekPreviewModel` + `PreviewThumbnailProvider`, or `AbLoopModel` -> `MpvEngine`/`PlaybackViewModel`/`PlayerScreen`.
