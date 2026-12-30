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
        {
            2,
            "catalog_fts5_v2",
            R"SQL(
CREATE VIRTUAL TABLE IF NOT EXISTS catalog_fts USING fts5(
    title,
    artist,
    album,
    relative_path,
    tokenize = 'unicode61 remove_diacritics 1'
);

INSERT INTO catalog_fts(rowid, title, artist, album, relative_path)
SELECT m.id,
       COALESCE(md.title, ''),
       COALESCE(md.artist, ''),
       COALESCE(md.album, ''),
       m.relative_path
FROM media_item m
LEFT JOIN metadata md ON md.media_id = m.id
WHERE m.tombstone_at_ms IS NULL;

CREATE TRIGGER IF NOT EXISTS trg_media_item_fts_insert
AFTER INSERT ON media_item
WHEN new.tombstone_at_ms IS NULL
BEGIN
    DELETE FROM catalog_fts WHERE rowid = new.id;
    INSERT INTO catalog_fts(rowid, title, artist, album, relative_path)
    VALUES(new.id, '', '', '', new.relative_path);
END;

CREATE TRIGGER IF NOT EXISTS trg_media_item_fts_update
AFTER UPDATE OF relative_path, tombstone_at_ms ON media_item
BEGIN
    DELETE FROM catalog_fts WHERE rowid = old.id;
    INSERT INTO catalog_fts(rowid, title, artist, album, relative_path)
    SELECT m.id,
           COALESCE(md.title, ''),
           COALESCE(md.artist, ''),
           COALESCE(md.album, ''),
           m.relative_path
    FROM media_item m
    LEFT JOIN metadata md ON md.media_id = m.id
    WHERE m.id = new.id AND m.tombstone_at_ms IS NULL;
END;

CREATE TRIGGER IF NOT EXISTS trg_media_item_fts_delete
AFTER DELETE ON media_item
BEGIN
    DELETE FROM catalog_fts WHERE rowid = old.id;
END;

CREATE TRIGGER IF NOT EXISTS trg_metadata_fts_insert
AFTER INSERT ON metadata
BEGIN
    DELETE FROM catalog_fts WHERE rowid = new.media_id;
    INSERT INTO catalog_fts(rowid, title, artist, album, relative_path)
    SELECT m.id,
           COALESCE(new.title, ''),
           COALESCE(new.artist, ''),
           COALESCE(new.album, ''),
           m.relative_path
    FROM media_item m
    WHERE m.id = new.media_id AND m.tombstone_at_ms IS NULL;
END;

CREATE TRIGGER IF NOT EXISTS trg_metadata_fts_update
AFTER UPDATE OF title, artist, album ON metadata
BEGIN
    DELETE FROM catalog_fts WHERE rowid = new.media_id;
    INSERT INTO catalog_fts(rowid, title, artist, album, relative_path)
    SELECT m.id,
           COALESCE(new.title, ''),
           COALESCE(new.artist, ''),
           COALESCE(new.album, ''),
           m.relative_path
    FROM media_item m
    WHERE m.id = new.media_id AND m.tombstone_at_ms IS NULL;
END;

CREATE TRIGGER IF NOT EXISTS trg_metadata_fts_delete
AFTER DELETE ON metadata
BEGIN
    DELETE FROM catalog_fts WHERE rowid = old.media_id;
    INSERT INTO catalog_fts(rowid, title, artist, album, relative_path)
    SELECT m.id, '', '', '', m.relative_path
    FROM media_item m
    WHERE m.id = old.media_id AND m.tombstone_at_ms IS NULL;
END;

INSERT OR REPLACE INTO schema_meta(key, value) VALUES('schema_version', '2');
)SQL",
        },
        {
            3,
            "catalog_playlists_queue_v3",
            R"SQL(
CREATE TABLE IF NOT EXISTS smart_playlist (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL,
    filter_json TEXT NOT NULL DEFAULT '{}',
    created_at_ms INTEGER NOT NULL,
    updated_at_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS saved_queue_state (
    id INTEGER PRIMARY KEY CHECK (id = 1),
    active_index INTEGER NOT NULL DEFAULT 0,
    position_ms INTEGER NOT NULL DEFAULT 0,
    updated_at_ms INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS saved_queue_entry (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    media_id INTEGER REFERENCES media_item(id) ON DELETE SET NULL,
    locator_value TEXT NOT NULL,
    locator_hash TEXT NOT NULL DEFAULT '',
    title TEXT NOT NULL DEFAULT '',
    position_index INTEGER NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_saved_queue_order ON saved_queue_entry(position_index);

INSERT OR REPLACE INTO schema_meta(key, value) VALUES('schema_version', '3');
)SQL",
        },
        {
            4,
            "catalog_bookmark_note_v4",
            R"SQL(
ALTER TABLE bookmark ADD COLUMN note TEXT NOT NULL DEFAULT '';

INSERT OR REPLACE INTO schema_meta(key, value) VALUES('schema_version', '4');
)SQL",
        },
    };
}

} // namespace aurora::catalog
