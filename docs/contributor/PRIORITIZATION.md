# Feature Prioritization Rubric & Ranked Backlog (Slice 159)

## 1. Scoring Rubric (Weighted 1–5)

| Criterion | Weight | Description |
|---|---:|---|
| Playback Reliability Impact | `30%` | Fixes crashes, A/V sync drift, or format compatibility |
| Security & Privacy Risk Reduction | `25%` | Reduces attack surface, redaction, or supply-chain risk |
| User Impact & Accessibility | `20%` | Broad usability, keyboard/screen-reader, or core playback UX |
| Platform Coverage | `15%` | Benefits Windows, macOS, Linux, and Android consistently |
| Maintenance Cost (inverse) | `10%` | Long-term complexity and test burden |

## 2. Hard Rules (Non-Negotiable)

1. **Reliability, security, and accessibility regressions always outrank new features.**
2. Any feature requiring a new network capability must pass a threat model review (`docs/security/THREAT_MODEL.md`) before implementation.
3. **AI/ML Feature Policy:** Must be optional, local-first, never a playback dependency, scoped in a separate ADR, and **off by default**.

## 3. Ranked Post-MVP Backlog

| Rank | Item | Score | Rationale |
|---:|---|---:|---|
| 1 | Addendum Geometry, Window Modes, Audio Passthrough (`163`–`165`) | `4.6` | High daily-driver playback utility, offline, low risk |
| 2 | Seek-Preview Thumbnails & Per-File Memory (`167`–`170`) | `4.4` | High user impact using existing `ThumbnailCache` & SQLite |
| 3 | Portable Mode & Collections/Tags (`171`–`172`) | `4.1` | Clean offline quality-of-life improvements |
| 4 | Render Quality Profiles & Stream Quality Selection (`177`–`178`) | `3.9` | Builds on existing `hdr_color` and `protocols` |
| 5 | Casting (`Slice 115` deferred) | `2.8` | High protocol/network maintenance cost; deferred |
| 6 | Multi-Window Design (`Slice 179`) | `2.5` | Design record only until single-window stability matures |
