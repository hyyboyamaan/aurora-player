# ADR-0027: Multiple Windows Design Record (Slice 179)

- **Status:** Accepted (Decision: **Defer** multi-window single-process support; retain `--new-instance` from Slice 080)
- **Date:** 2026-12-30
- **Related Slices:** 080 (`Single-instance & CLI`), 157 (`Release Checklist`), 179 (`Multiple windows design`)

## 1. Context

Aurora Player currently runs a single-instance desktop shell (`SingleInstanceGuard`) with an explicit `--new-instance` CLI escape hatch (Slice 080) for users who want a separate OS window. Supporting multiple player windows inside a single process requires evaluating architectural options, OS-integration conflicts, and refactoring cost.

## 2. Options Compared

| Option | Architecture | Pros | Cons |
|---|---|---|---|
| **A. Independent Engines per Window** | One `PlaybackService` + `MpvEngine` + `PlaybackViewModel` per window | Isolated playback state, independent timelines/audio | High RAM/VRAM per libmpv instance (~80-200 MB+ each), competing OS media sessions and audio focus |
| **B. Single Engine with Multiple Views** | One `MpvEngine` shared across windows/popouts | Lower memory footprint | Cannot play two independent media files simultaneously; complex render-target routing |
| **C. Existing `--new-instance` (Status Quo)** | Separate OS process when explicitly requested | Zero single-process complexity, crash isolation, already implemented in Slice 080 | Separate process memory and separate OS identity; no shared in-memory queue |

*(Browser-style in-window tabs are explicitly excluded from scope.)*

## 3. Conflict Inventory

1. **Audio Focus & Output:** Multiple concurrent active windows compete for exclusive/ducking audio focus; requires per-window focus arbitration or "pause background window on focus" policy.
2. **Idle / Power Inhibition:** `PowerInhibitor` must reference-count active playing windows so pausing one window does not release display sleep inhibition while another window is still playing.
3. **OS Media Keys & Now-Playing (MPRIS / SMTC):** Desktop media keys and OS now-playing widgets expect a single primary active session; requires active-window tracking to switch MPRIS/SMTC metadata and route hardware play/pause keys.
4. **Single-Instance Forwarding:** OS file-open events must decide whether to route into the last-focused window, open a new window, or replace the active item.
5. **Settings Ownership:**Concurrent writes to `JsonSettingsStore` from multiple windows risk last-writer-wins races unless routed through one coordinator.
6. **Library & History Writes (SQLite):** Concurrent playback history, resume-position, and per-file preference writes require WAL-safe serialization or a single DB writer queue.
7. **Memory & GPU Budget:** Multiple libmpv OpenGL/RHI contexts multiply decoder buffers, shader caches, and GPU texture allocations.

## 4. Required Refactors & Effort Estimate

- **Composition Root per Window (`AppComposition`):** Split global singleton services (DB, settings, shortcuts, theme) from per-window controllers (`PlaybackService`, `MpvEngine`, `PlaybackViewModel`, `WindowController`).
- **Engine Pool & Arbitration:** Introduce `WindowSessionCoordinator` for audio focus, MPRIS/SMTC active-target switching, and reference-counted `PowerInhibitor`.
- **Tests:** Multi-window lifecycle, concurrent DB write stress, power-inhibition refcount, and media-key routing tests.
- **Estimated Effort:** ~4-6 engineering weeks across app composition, platform adapters, and QML shell, plus cross-platform QA.

## 5. Recommendation & Measurable Triggers

**Recommendation: Defer** single-process multi-window support for v1.0.

- **Minimal Existing Alternative:** Users needing simultaneous windows today can launch `aurora --new-instance <media>` (Slice 080).
- **Revisit Triggers (any one met post-release):**
  1. **User Demand:** Multi-window playback ranks in the top 3 requested features in post-v1.0 issue tracking (>= 50 unique requests or >= 10% survey share).
  2. **Measured Need:** Picture-in-Picture / secondary-monitor comparison workflows prove `--new-instance` memory/startup overhead (> 250 ms launch or > 150 MB duplicate overhead) blocks real users.
