# Aurora Player User Data Export Format

Version: `1`

## Overview

Aurora Player supports offline export and import of user-authored library data in a versioned JSON document. By default, absolute filesystem paths are redacted (`include_absolute_paths: false`) so exports can be shared or backed up without leaking local directory structures.

## Top-Level Schema (`schema_version = 1`)

```json
{
  "schema_version": 1,
  "exported_at_ms": 1735500000000,
  "include_absolute_paths": false,
  "playlists": [
    {
      "name": "Favorites",
      "entries": [
        {
          "locator_hash": "sha256:...",
          "relative_path": "music/track.flac",
          "locator_value": ""
        }
      ]
    }
  ],
  "watch_history": [
    {
      "locator_hash": "sha256:...",
      "position_ms": 42000,
      "duration_ms": 180000,
      "play_count": 1,
      "completed": false,
      "last_played_ms": 1735500000000
    }
  ],
  "bookmarks": [
    {
      "locator_hash": "sha256:...",
      "position_ms": 15000,
      "label": "Intro",
      "created_at_ms": 1735500000000
    }
  ],
  "settings": {
    "playback.volume": "80"
  }
}
```

## Security & Validation Rules

- **Path Redaction**: When `include_absolute_paths` is `false`, `locator_value` is omitted (`""`) and items are matched on import by `locator_hash` or `relative_path`.
- **Hostile Payload Rejection**:
  - Payloads exceeding `16 MiB` (configurable via `ImportLimits`) are rejected before parsing.
  - `schema_version` must be `1`.
  - Relative paths containing `..` traversal segments, NUL bytes, or control characters are rejected.
  - Negative timestamps or positions are rejected.
  - All database writes execute inside a single `SQLite` transaction with automatic rollback on any validation or write error.
- **Dry-Run Preview**: `previewImport` validates the payload and returns entry counts without modifying the database or settings.
