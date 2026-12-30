# HANDOFF.md — Current Operational State & Continuity

## 1. Handoff Metadata

- **Last Updated**: `2026-12-30`
- **Current Branch**: `main`
- **Latest Verified Commit**: `b891582` *(Slice 107; Slice 108 + memory sync commit follows)*
- **Current Milestone**: **Phase 7 Complete (`096`–`108`)**; ready for **Slice 109 — Credential store abstraction** (Phase 8)
- **Current Phase**: `P7` (Phase 7 — Advanced Playback & Subtitles) -> `P8` next
- **Current Slice**: `null` (no slice `in_progress`)

## 2. Overall Progress

Source of truth: `docs/agent/states.json`

- **Total Slices**: `179` (`162` core + `17` addendum)
- **Completed (`done`)**: `108` (`60.3%`) — Slices `001`–`108`
- **Pending (`pending`)**: `71` — Slices `109`–`179`
- **In Progress (`in_progress`)**: `0`
- **Blocked (`blocked`)**: `0`

## 3. Recently Completed Work

Completed in the **Slices 096–108** Phase 7 batch (each slice committed individually):
- **Slice 096 (`1a5f81e`) — Chapters**: `ChapterInfo` normalization, live `mpv` `chapter-list` node parsing, `PlaybackService` next/prev/jumpToChapter, `PgUp`/`PgDown` shortcuts + `SHORTCUTS.md`.
- **Slice 097 (`5e2917c`) — Bookmarks**: Schema v4 (`bookmark.note`), `BookmarkService` with UTF-8/length caps and relocation lookup (`catalog.bookmarks`).
- **Slice 098 (`17a866b`) — Frame stepping & A-B repeat**: `AbLoopModel`, `MpvEngine` `frame-step`/`frame-back-step`, `PlaybackService` auto-pause & A-B wrap, `,`/`.`/`L` shortcuts (`playback.abloop`).
- **Slice 099 (`640d443`) — Equalizer**: `EqualizerModel` (10-band, presets, DRC, `alimiter`, soft-boost limiter guard, typed `af` filter chain) (`playback.equalizer`).
- **Slice 100 (`5fae18d`) — Video adjustment controls**: `VideoAdjustModel` capability-gated controls (`playback.video_adjust`).
- **Slice 101 (`7f499d0`) — Audio visualization**: `AudioVisualizer` (Off default, bounded ring buffer, `<=3Hz` photosensitivity guard) (`playback.visualization`).
- **Slice 102 (`df7b2f2`) — HDR and color handling**: `docs/architecture/HDR_COLOR.md`, `docs/qa/HDR_MATRIX.md`, `ColorPipeline` (`playback.hdr_color`).
- **Slice 103 (`0421d47`) — Hardware decode diagnostics**: `DecodePathInfo` & `HwdecDiagnostics` (`playback.hwdec_info`).
- **Slice 104 (`e29404d`) — Hardware decode fallback**: `HwdecFallbackPolicy` (`playback.hwdec_fallback`).
- **Slice 105 (`b5317fe`) — Loudness and ReplayGain**: `ReplayGainModel` (`playback.replaygain`).
- **Slice 106 (`3a13e33`) — Subtitle styling controls**: `SubtitleStyleModel` & `docs/qa/SUBTITLES.md` (`playback.sub_style`).
- **Slice 107 (`b891582`) — Playback statistics overlay**: `StatsOverlayModel` & `I` shortcut (`ui.stats_overlay`).
- **Slice 108 — Network stream baseline**: `NetworkUrl` & `NetworkStreamPolicy` (`playback.network_stream`).

## 4. Current Work

No slice is currently in progress (`current_slice: null`).

## 5. Next Action

1. **Next eligible slice**: **Slice 109 — Credential store abstraction** (`docs/AI_AGENT_SLICES.md`, Phase 8 — Network, subtitles, and advanced I/O).

## 6. Outstanding Issues

- **Platform Hardware QA (`BLOCKED`)**: Manual hardware/VM QA checklists remain `BLOCKED` in `docs/qa/*.md` where physical hardware/live session is required.
- **Remote GitHub Actions CI**: Private-repo monthly quota exhausted until next billing cycle; local Windows `dev-debug` + WSL2 Ubuntu 24.04 (`ci-linux`, `asan`, `tsan`) provide local verification.

## 7. Verification and CI Status

- **Windows Full CTest (`ctest --preset dev-debug --output-on-failure`)**: Verified after `508089c` (see run output).
- **QML Lint / Token Lint / Boundary / Format / Dependency Pins / Action Pins / CINS Verify**: **ALL PASSED (`exit 0`)**.
