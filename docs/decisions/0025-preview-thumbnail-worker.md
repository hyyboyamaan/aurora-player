# ADR-0025: Bounded Seek-Preview Thumbnail Worker (Slice 167)

- **Status:** Accepted
- **Date:** 2026-12-30
- **Related Slices:** 091, 140, 167, 168

## Context

Seek-preview scrubbing requires fast frame thumbnails without disturbing the active `PlaybackEngine` pipeline or exhausting memory/CPU during rapid scrubbing.

## Decision

1. **Isolated Decode Worker (`IThumbnailProvider`):** Decode preview frames outside the main playback handle behind `IThumbnailProvider` with `1–2` worker slots, per-request timeouts, and request coalescing (latest scrub timestamp supersedes pending requests for the same `mediaId`).
2. **Comparison (Headless Second `mpv` Handle vs `ffmpeg` Subprocess):**
   - Second headless `mpv` handle (`vo=null`, `screenshot-raw`): lower per-seek startup (`~15–40 ms` warm seek) once opened, ~`25–45 MiB` RSS per handle.
   - `ffmpeg` one-shot CLI per frame: process spawn overhead (`~80–150 ms` on Windows), lower idle RSS (`0 MiB` when idle).
   - **Chosen Architecture:** Abstract behind `IThumbnailProvider` with a single warm bounded worker + `BoundedLruByteCache`, negative-caching failures with expiry, excluding network streams by default, and halting pre-generation whenever `AppActivityPolicy` marks the app inactive.
