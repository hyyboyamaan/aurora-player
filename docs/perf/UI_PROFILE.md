# QML / UI Profiling & Optimization Report (Slice 137)

> **Banner:** measurements, not marketing

## 1. Measurement Environment

- **Command:** `python tools/benchmarks/run.py --ui --reps 2` (and `--all --reps 2` at `ebbb34c`)
- **Platform:** Windows (`dev-debug`, Qt 6.12.1 offscreen headless smoke + layout suite)
- **Accessibility & UI Regression Gate:** `ctest --preset dev-debug -R "^ui\.(a11y|shell_smoke|player_layout)$"`

## 2. Measured Baseline

| Metric / Scenario | Median (ms) | Notes |
|---|---:|---|
| `ui_shell_and_layout` (offscreen `ui.shell_smoke` + `ui.player_layout`) | `820.31` | Process launch + QML engine startup + layout checks |

## 3. Hotspot Audit & Architectural Findings

1. **List Virtualization (`LibraryScreen.qml`, `AuroraQueuePanel.qml`)**: Already uses virtualized `ListView` delegates with bounded item height and asynchronous thumbnail loading (`ThumbnailCache`), avoiding full-library instantiation on the UI thread.
2. **Overlay & Subtitle Clearance (`PlayerScreen.qml`)**: Uses direct property bindings without timer polling when idle; reduced-motion bypasses fade animations (`Theme.reducedMotion`).
3. **No Speculative Micro-Optimizations**: Per Slice 137 policy (`Fix only measured UI hotspots`), no speculative QML rewrites were introduced beyond the existing virtualized/lazy layout structure; `ui.a11y`, `ui.shell_smoke`, and `ui.player_layout` remain green.
