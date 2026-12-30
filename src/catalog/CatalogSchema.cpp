#include "aurora/catalog/CatalogSchema.hpp"

namespace aurora::catalog {

std::vector<aurora::persistence::MigrationStep> catalogSchemaMigrations() {
    return {
        {
            1,
            "catalog_schema_v1",
            R"SQL(
CREATE TABLE IF NOT EXISTS schema_meta (
    key TEXT PRIMARY KEY,
    value TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS library_root (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    kind INTEGER NOT NULL,
    root_uri TEXT NOT NULL UNIQUE,
    display_name TEXT NOT NULL,
    enabled INTEGER NOT NULL DEFAULT 1,
    consent_accepted_at_ms INTEGER NOT NULL,
    created_at_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS media_item (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    root_id INTEGER REFERENCES library_root(id) ON DELETE CASCADE,
    locator_kind INTEGER NOT NULL,
    locator_value TEXT NOT NULL,
    locator_hash TEXT NOT NULL UNIQUE,
    relative_path TEXT NOT NULL DEFAULT '',
    file_size_bytes INTEGER NOT NULL DEFAULT 0,
    mtime_ms INTEGER NOT NULL DEFAULT 0,
    media_kind INTEGER NOT NULL DEFAULT 0,
    tombstone_at_ms INTEGER,
    created_at_ms INTEGER NOT NULL,
    updated_at_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS metadata (
    media_id INTEGER PRIMARY KEY REFERENCES media_item(id) ON DELETE CASCADE,
    title TEXT NOT NULL DEFAULT '',
    artist TEXT NOT NULL DEFAULT '',
    album TEXT NOT NULL DEFAULT '',
    duration_ms INTEGER NOT NULL DEFAULT 0,
    video_codec TEXT NOT NULL DEFAULT '',
    audio_codec TEXT NOT NULL DEFAULT '',
    width INTEGER NOT NULL DEFAULT 0,
    height INTEGER NOT NULL DEFAULT 0,
    channels INTEGER NOT NULL DEFAULT 0,
    chapters_json TEXT NOT NULL DEFAULT '[]',
    tags_json TEXT NOT NULL DEFAULT '{}',
    extraction_error TEXT NOT NULL DEFAULT '',
    extracted_at_ms INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS watch_state (
    media_id INTEGER PRIMARY KEY REFERENCES media_item(id) ON DELETE CASCADE,
    position_ms INTEGER NOT NULL DEFAULT 0,
    duration_ms INTEGER NOT NULL DEFAULT 0,
    play_count INTEGER NOT NULL DEFAULT 0,
    completed INTEGER NOT NULL DEFAULT 0,
    last_played_ms INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS playlist (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL,
    created_at_ms INTEGER NOT NULL,
    updated_at_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS playlist_entry (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    playlist_id INTEGER NOT NULL REFERENCES playlist(id) ON DELETE CASCADE,
    media_id INTEGER NOT NULL REFERENCES media_item(id) ON DELETE CASCADE,
    position_index INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS bookmark (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    media_id INTEGER NOT NULL REFERENCES media_item(id) ON DELETE CASCADE,
    position_ms INTEGER NOT NULL,
    label TEXT NOT NULL DEFAULT '',
    created_at_ms INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_media_locator_hash ON media_item(locator_hash);
CREATE INDEX IF NOT EXISTS idx_media_root_relpath ON media_item(root_id, relative_path);
CREATE INDEX IF NOT EXISTS idx_media_kind_tombstone ON media_item(media_kind, tombstone_at_ms);
CREATE INDEX IF NOT EXISTS idx_watch_last_played ON watch_state(last_played_ms DESC);
CREATE INDEX IF NOT EXISTS idx_playlist_entry_order ON playlist_entry(playlist_id, position_index);
CREATE INDEX IF NOT EXISTS idx_bookmark_media ON bookmark(media_id, position_ms);

INSERT OR IGNORE INTO schema_meta(key, value) VALUES('schema_version', '1');
)SQL",
        },
    };
}

} // namespace aurora::catalog
