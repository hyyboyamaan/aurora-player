# Catalog Schema v1 (`docs/architecture/CATALOG_SCHEMA.md`)

## Entity-Relationship Diagram

```mermaid
erDiagram
    library_root ||--o{ media_item : "owns (ON DELETE CASCADE)"
    media_item ||--o| metadata : "has (ON DELETE CASCADE)"
    media_item ||--o| watch_state : "tracks (ON DELETE CASCADE)"
    media_item ||--o{ playlist_entry : "referenced by (ON DELETE CASCADE)"
    media_item ||--o{ bookmark : "has (ON DELETE CASCADE)"
    playlist ||--o{ playlist_entry : "contains (ON DELETE CASCADE)"

    library_root {
        INTEGER id PK
        INTEGER kind
        TEXT root_uri UNIQUE
        TEXT display_name
        INTEGER enabled
        INTEGER consent_accepted_at_ms
        INTEGER created_at_ms
    }

    media_item {
        INTEGER id PK
        INTEGER root_id FK
        INTEGER locator_kind
        TEXT locator_value
        TEXT locator_hash UNIQUE
        TEXT relative_path
        INTEGER file_size_bytes
        INTEGER mtime_ms
        INTEGER media_kind
        INTEGER tombstone_at_ms
        INTEGER created_at_ms
        INTEGER updated_at_ms
    }

    metadata {
        INTEGER media_id PK
        TEXT title
        TEXT artist
        TEXT album
        INTEGER duration_ms
        TEXT video_codec
        TEXT audio_codec
        INTEGER width
        INTEGER height
        INTEGER channels
        TEXT chapters_json
        TEXT tags_json
        TEXT extraction_error
        INTEGER extracted_at_ms
    }

    watch_state {
        INTEGER media_id PK
        INTEGER position_ms
        INTEGER duration_ms
        INTEGER play_count
        INTEGER completed
        INTEGER last_played_ms
    }

    playlist {
        INTEGER id PK
        TEXT name
        INTEGER created_at_ms
        INTEGER updated_at_ms
    }

    playlist_entry {
        INTEGER id PK
        INTEGER playlist_id FK
        INTEGER media_id FK
        INTEGER position_index
    }

    bookmark {
        INTEGER id PK
        INTEGER media_id FK
        INTEGER position_ms
        TEXT label
        INTEGER created_at_ms
    }

    schema_meta {
        TEXT key PK
        TEXT value
    }
```

## Index Policy

- `idx_media_locator_hash` (`media_item(locator_hash)`): fast lookup/upsert by stable locator hash.
- `idx_media_root_relpath` (`media_item(root_id, relative_path)`): fast root-relative lookup and incremental rescan without duplicating absolute paths.
- `idx_media_kind_tombstone` (`media_item(media_kind, tombstone_at_ms)`): fast paged library filtering by Video/Audio excluding tombstoned items.
- `idx_watch_last_played` (`watch_state(last_played_ms DESC)`): fast Recent playback queries.
- `idx_playlist_entry_order` (`playlist_entry(playlist_id, position_index)`): ordered playlist loading.
- `idx_bookmark_media` (`bookmark(media_id, position_ms)`): ordered per-item bookmark queries.
