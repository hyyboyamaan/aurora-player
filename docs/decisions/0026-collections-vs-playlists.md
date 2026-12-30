# ADR-0026: Manual Collections vs Playlists (Slice 171)

- **Status:** Accepted
- **Date:** 2026-12-30
- **Related Slices:** 094, 171

## Decision

Manual **Collections** are modeled separately from **Playlists**:
- **Playlists** are ordered playback sequences (M3U/JSON exportable, played sequentially or shuffled in `PlaybackQueue`).
- **Collections** are unordered library groupings (e.g., "Documentaries", "4K Reference") alongside **Favorites** and **Tags** for library filtering and organization.
