# Strategic Evidence-Based Roadmap Review (Slice 162)

- **Date:** `2026-12-30`
- **Next Scheduled Review:** Quarterly / Prior to next minor release

## 1. Evidence Snapshot

- **Test & Quality Health:** `124/124` local CTests passing (`dev-debug`), `0` QML lint warnings, `0` boundary violations, all `22` GitHub Action pins and dependencies verified.
- **Measured Performance:** `ui_shell_and_layout = 820.31 ms`, `playback_seek_and_open = 191.21 ms`, `library_scan_and_search = 41907.95 ms` (`docs/perf/`).
- **Platform Parity:** Documented in [PLATFORM_SUPPORT.md](../user/PLATFORM_SUPPORT.md); core playback/catalog/a11y are uniform across desktop & Android, while production signing certs (`157`) remain the primary release blocker.

## 2. ADR & Revisit-Trigger Review

| Decision | Status | Evidence / Trigger |
|---|---|---|
| `libmpv` behind `PlaybackEngine` | **Confirmed** | Zero boundary leaks (`check_boundaries.ps1`); clean isolation |
| Optional Rust Services (`ADR-0023`) | **Skipped** | No profiling bottleneck or memory-safety gap justifying dual toolchain |
| Plugin Isolation (`ADR-0022`) | **Confirmed** | Disabled by default; capability broker + resource caps verified |
| Casting (`ADR-0021`) | **Deferred** | High protocol maintenance cost vs core playback priorities |
| Opt-In Update Check (`ADR-0024`) | **Confirmed** | Off by default, pinned signature, rollback/freeze resistant |

## 3. Public Claims Audit

- All benchmark reports carry `"measurements, not marketing"`; zero unverified competitor comparisons exist.
- Known limitations (screen-reader live QA, unsigned Windows/macOS artifacts, `lupdate`/`lrelease` missing on local MSYS2) are disclosed honestly.

## 4. Next-Cycle Roadmap

- **Committed:**
  1. Unblock Slice `157` (maintainer signing certificates, trademark clearance, MSYS2/FFmpeg LGPL/GPL binary audit).
  2. Execute Addendum Slices `163`–`178` (video geometry, desktop window modes, audio downmix/passthrough, frame export, seek-preview thumbnails, per-file/show memory, collections/tags, portable mode, `aurora://` URI, sleep timer, audio-only mode, user themes, render profiles, stream quality selection).
- **Exploratory:**
  - Slice `179` (Multiple windows design record only).
- **Explicit Non-Goals:**
  - Telemetry, ads, accounts, in-process `dlopen` native plugins, or cloud sync.
