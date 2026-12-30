#include "aurora/catalog/CatalogRepositories.hpp"

namespace aurora::catalog {
namespace {

using aurora::domain::errors::Result;

} // namespace

Result<std::int64_t> SqliteLibraryRootRepository::insert(const LibraryRootRecord& root) {
    auto stmtRes =
        db_.prepare("INSERT INTO library_root(kind, root_uri, display_name, enabled, "
                    "consent_accepted_at_ms, created_at_ms) VALUES(?1, ?2, ?3, ?4, ?5, ?6);");
    if (stmtRes.isErr()) {
        return Result<std::int64_t>::err(stmtRes.error());
    }
    auto& s = stmtRes.value();
    if (auto r = s.bindInt64(1, root.kind); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindText(2, root.rootUri); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindText(3, root.displayName); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindInt64(4, root.enabled ? 1 : 0); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindInt64(5, root.consentAcceptedAtMs); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindInt64(6, root.createdAtMs); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.step(); r.isErr())
        return Result<std::int64_t>::err(r.error());
    return Result<std::int64_t>::ok(db_.lastInsertRowId());
}

Result<std::vector<LibraryRootRecord>> SqliteLibraryRootRepository::listAll() const {
    auto stmtRes = db_.prepare(
        "SELECT id, kind, root_uri, display_name, enabled, consent_accepted_at_ms, created_at_ms "
        "FROM library_root ORDER BY id ASC;");
    if (stmtRes.isErr()) {
        return Result<std::vector<LibraryRootRecord>>::err(stmtRes.error());
    }
    auto& s = stmtRes.value();
    std::vector<LibraryRootRecord> out;
    while (true) {
        auto stepRes = s.step();
        if (stepRes.isErr()) {
            return Result<std::vector<LibraryRootRecord>>::err(stepRes.error());
        }
        if (!stepRes.value()) {
            break;
        }
        LibraryRootRecord rec;
        rec.id = s.columnInt64(0);
        rec.kind = static_cast<std::int32_t>(s.columnInt64(1));
        rec.rootUri = s.columnText(2);
        rec.displayName = s.columnText(3);
        rec.enabled = s.columnInt64(4) != 0;
        rec.consentAcceptedAtMs = s.columnInt64(5);
        rec.createdAtMs = s.columnInt64(6);
        out.push_back(std::move(rec));
    }
    return Result<std::vector<LibraryRootRecord>>::ok(std::move(out));
}

Result<void> SqliteLibraryRootRepository::removeById(std::int64_t rootId) {
    auto stmtRes = db_.prepare("DELETE FROM library_root WHERE id = ?1;");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    if (auto r = stmtRes.value().bindInt64(1, rootId); r.isErr()) {
        return r;
    }
    auto stepRes = stmtRes.value().step();
    if (stepRes.isErr()) {
        return Result<void>::err(stepRes.error());
    }
    return Result<void>::ok();
}

Result<std::int64_t> SqliteMediaRepository::upsert(const MediaItemRecord& item) {
    auto stmtRes = db_.prepare(
        "INSERT INTO media_item(root_id, locator_kind, locator_value, locator_hash, "
        "relative_path, file_size_bytes, mtime_ms, media_kind, tombstone_at_ms, "
        "created_at_ms, updated_at_ms) VALUES(?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11) "
        "ON CONFLICT(locator_hash) DO UPDATE SET "
        "root_id = excluded.root_id, locator_kind = excluded.locator_kind, "
        "locator_value = excluded.locator_value, relative_path = excluded.relative_path, "
        "file_size_bytes = excluded.file_size_bytes, mtime_ms = excluded.mtime_ms, "
        "media_kind = excluded.media_kind, tombstone_at_ms = excluded.tombstone_at_ms, "
        "updated_at_ms = excluded.updated_at_ms "
        "RETURNING id;");
    if (stmtRes.isErr()) {
        return Result<std::int64_t>::err(stmtRes.error());
    }
    auto& s = stmtRes.value();
    if (item.rootId.has_value()) {
        if (auto r = s.bindInt64(1, *item.rootId); r.isErr())
            return Result<std::int64_t>::err(r.error());
    } else {
        if (auto r = s.bindNull(1); r.isErr())
            return Result<std::int64_t>::err(r.error());
    }
    if (auto r = s.bindInt64(2, item.locatorKind); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindText(3, item.locatorValue); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindText(4, item.locatorHash); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindText(5, item.relativePath); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindInt64(6, item.fileSizeBytes); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindInt64(7, item.mtimeMs); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindInt64(8, static_cast<std::int64_t>(item.mediaKind)); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (item.tombstoneAtMs.has_value()) {
        if (auto r = s.bindInt64(9, *item.tombstoneAtMs); r.isErr())
            return Result<std::int64_t>::err(r.error());
    } else {
        if (auto r = s.bindNull(9); r.isErr())
            return Result<std::int64_t>::err(r.error());
    }
    if (auto r = s.bindInt64(10, item.createdAtMs); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindInt64(11, item.updatedAtMs); r.isErr())
        return Result<std::int64_t>::err(r.error());

    auto stepRes = s.step();
    if (stepRes.isErr()) {
        return Result<std::int64_t>::err(stepRes.error());
    }
    return Result<std::int64_t>::ok(s.columnInt64(0));
}

Result<std::optional<MediaItemRecord>>
SqliteMediaRepository::findByLocatorHash(std::string_view locatorHash) const {
    auto stmtRes = db_.prepare(
        "SELECT id, root_id, locator_kind, locator_value, locator_hash, relative_path, "
        "file_size_bytes, mtime_ms, media_kind, tombstone_at_ms, created_at_ms, updated_at_ms "
        "FROM media_item WHERE locator_hash = ?1;");
    if (stmtRes.isErr()) {
        return Result<std::optional<MediaItemRecord>>::err(stmtRes.error());
    }
    auto& s = stmtRes.value();
    if (auto r = s.bindText(1, locatorHash); r.isErr()) {
        return Result<std::optional<MediaItemRecord>>::err(r.error());
    }
    auto stepRes = s.step();
    if (stepRes.isErr()) {
        return Result<std::optional<MediaItemRecord>>::err(stepRes.error());
    }
    if (!stepRes.value()) {
        return Result<std::optional<MediaItemRecord>>::ok(std::nullopt);
    }
    MediaItemRecord rec;
    rec.id = s.columnInt64(0);
    if (!s.isNull(1))
        rec.rootId = s.columnInt64(1);
    rec.locatorKind = static_cast<std::int32_t>(s.columnInt64(2));
    rec.locatorValue = s.columnText(3);
    rec.locatorHash = s.columnText(4);
    rec.relativePath = s.columnText(5);
    rec.fileSizeBytes = s.columnInt64(6);
    rec.mtimeMs = s.columnInt64(7);
    rec.mediaKind = static_cast<CatalogMediaKind>(s.columnInt64(8));
    if (!s.isNull(9))
        rec.tombstoneAtMs = s.columnInt64(9);
    rec.createdAtMs = s.columnInt64(10);
    rec.updatedAtMs = s.columnInt64(11);
    return Result<std::optional<MediaItemRecord>>::ok(std::move(rec));
}

Result<std::vector<MediaItemRecord>>
SqliteMediaRepository::listByKindPaged(CatalogMediaKind kind, int limit, int offset) const {
    auto stmtRes = db_.prepare(
        "SELECT id, root_id, locator_kind, locator_value, locator_hash, relative_path, "
        "file_size_bytes, mtime_ms, media_kind, tombstone_at_ms, created_at_ms, updated_at_ms "
        "FROM media_item WHERE media_kind = ?1 AND tombstone_at_ms IS NULL "
        "ORDER BY id ASC LIMIT ?2 OFFSET ?3;");
    if (stmtRes.isErr()) {
        return Result<std::vector<MediaItemRecord>>::err(stmtRes.error());
    }
    auto& s = stmtRes.value();
    if (auto r = s.bindInt64(1, static_cast<std::int64_t>(kind)); r.isErr())
        return Result<std::vector<MediaItemRecord>>::err(r.error());
    if (auto r = s.bindInt64(2, limit); r.isErr())
        return Result<std::vector<MediaItemRecord>>::err(r.error());
    if (auto r = s.bindInt64(3, offset); r.isErr())
        return Result<std::vector<MediaItemRecord>>::err(r.error());

    std::vector<MediaItemRecord> out;
    while (true) {
        auto stepRes = s.step();
        if (stepRes.isErr())
            return Result<std::vector<MediaItemRecord>>::err(stepRes.error());
        if (!stepRes.value())
            break;
        MediaItemRecord rec;
        rec.id = s.columnInt64(0);
        if (!s.isNull(1))
            rec.rootId = s.columnInt64(1);
        rec.locatorKind = static_cast<std::int32_t>(s.columnInt64(2));
        rec.locatorValue = s.columnText(3);
        rec.locatorHash = s.columnText(4);
        rec.relativePath = s.columnText(5);
        rec.fileSizeBytes = s.columnInt64(6);
        rec.mtimeMs = s.columnInt64(7);
        rec.mediaKind = static_cast<CatalogMediaKind>(s.columnInt64(8));
        rec.createdAtMs = s.columnInt64(10);
        rec.updatedAtMs = s.columnInt64(11);
        out.push_back(std::move(rec));
    }
    return Result<std::vector<MediaItemRecord>>::ok(std::move(out));
}

Result<void> SqliteMediaRepository::upsertMetadata(const MediaMetadataRecord& meta) {
    auto stmtRes = db_.prepare(
        "INSERT INTO metadata(media_id, title, artist, album, duration_ms, video_codec, "
        "audio_codec, width, height, channels, chapters_json, tags_json, extraction_error, "
        "extracted_at_ms) VALUES(?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14) "
        "ON CONFLICT(media_id) DO UPDATE SET "
        "title = excluded.title, artist = excluded.artist, album = excluded.album, "
        "duration_ms = excluded.duration_ms, video_codec = excluded.video_codec, "
        "audio_codec = excluded.audio_codec, width = excluded.width, height = excluded.height, "
        "channels = excluded.channels, chapters_json = excluded.chapters_json, "
        "tags_json = excluded.tags_json, extraction_error = excluded.extraction_error, "
        "extracted_at_ms = excluded.extracted_at_ms;");
    if (stmtRes.isErr())
        return Result<void>::err(stmtRes.error());
    auto& s = stmtRes.value();
    if (auto r = s.bindInt64(1, meta.mediaId); r.isErr())
        return r;
    if (auto r = s.bindText(2, meta.title); r.isErr())
        return r;
    if (auto r = s.bindText(3, meta.artist); r.isErr())
        return r;
    if (auto r = s.bindText(4, meta.album); r.isErr())
        return r;
    if (auto r = s.bindInt64(5, meta.durationMs); r.isErr())
        return r;
    if (auto r = s.bindText(6, meta.videoCodec); r.isErr())
        return r;
    if (auto r = s.bindText(7, meta.audioCodec); r.isErr())
        return r;
    if (auto r = s.bindInt64(8, meta.width); r.isErr())
        return r;
    if (auto r = s.bindInt64(9, meta.height); r.isErr())
        return r;
    if (auto r = s.bindInt64(10, meta.channels); r.isErr())
        return r;
    if (auto r = s.bindText(11, meta.chaptersJson); r.isErr())
        return r;
    if (auto r = s.bindText(12, meta.tagsJson); r.isErr())
        return r;
    if (auto r = s.bindText(13, meta.extractionError); r.isErr())
        return r;
    if (auto r = s.bindInt64(14, meta.extractedAtMs); r.isErr())
        return r;
    auto stepRes = s.step();
    if (stepRes.isErr())
        return Result<void>::err(stepRes.error());
    return Result<void>::ok();
}

Result<std::optional<MediaMetadataRecord>>
SqliteMediaRepository::findMetadata(std::int64_t mediaId) const {
    auto stmtRes = db_.prepare(
        "SELECT media_id, title, artist, album, duration_ms, video_codec, audio_codec, "
        "width, height, channels, chapters_json, tags_json, extraction_error, extracted_at_ms "
        "FROM metadata WHERE media_id = ?1;");
    if (stmtRes.isErr())
        return Result<std::optional<MediaMetadataRecord>>::err(stmtRes.error());
    auto& s = stmtRes.value();
    if (auto r = s.bindInt64(1, mediaId); r.isErr())
        return Result<std::optional<MediaMetadataRecord>>::err(r.error());
    auto stepRes = s.step();
    if (stepRes.isErr())
        return Result<std::optional<MediaMetadataRecord>>::err(stepRes.error());
    if (!stepRes.value())
        return Result<std::optional<MediaMetadataRecord>>::ok(std::nullopt);
    MediaMetadataRecord rec;
    rec.mediaId = s.columnInt64(0);
    rec.title = s.columnText(1);
    rec.artist = s.columnText(2);
    rec.album = s.columnText(3);
    rec.durationMs = s.columnInt64(4);
    rec.videoCodec = s.columnText(5);
    rec.audioCodec = s.columnText(6);
    rec.width = static_cast<std::int32_t>(s.columnInt64(7));
    rec.height = static_cast<std::int32_t>(s.columnInt64(8));
    rec.channels = static_cast<std::int32_t>(s.columnInt64(9));
    rec.chaptersJson = s.columnText(10);
    rec.tagsJson = s.columnText(11);
    rec.extractionError = s.columnText(12);
    rec.extractedAtMs = s.columnInt64(13);
    return Result<std::optional<MediaMetadataRecord>>::ok(std::move(rec));
}

Result<void> SqliteWatchStateRepository::upsert(const WatchStateRecord& state) {
    if (!historyEnabled_) {
        // Data-minimization: store nothing when history is disabled.
        return Result<void>::ok();
    }
    auto stmtRes = db_.prepare(
        "INSERT INTO watch_state(media_id, position_ms, duration_ms, play_count, completed, "
        "last_played_ms) VALUES(?1, ?2, ?3, ?4, ?5, ?6) "
        "ON CONFLICT(media_id) DO UPDATE SET "
        "position_ms = excluded.position_ms, duration_ms = excluded.duration_ms, "
        "play_count = excluded.play_count, completed = excluded.completed, "
        "last_played_ms = excluded.last_played_ms;");
    if (stmtRes.isErr())
        return Result<void>::err(stmtRes.error());
    auto& s = stmtRes.value();
    if (auto r = s.bindInt64(1, state.mediaId); r.isErr())
        return r;
    if (auto r = s.bindInt64(2, state.positionMs); r.isErr())
        return r;
    if (auto r = s.bindInt64(3, state.durationMs); r.isErr())
        return r;
    if (auto r = s.bindInt64(4, state.playCount); r.isErr())
        return r;
    if (auto r = s.bindInt64(5, state.completed ? 1 : 0); r.isErr())
        return r;
    if (auto r = s.bindInt64(6, state.lastPlayedMs); r.isErr())
        return r;
    auto stepRes = s.step();
    if (stepRes.isErr())
        return Result<void>::err(stepRes.error());
    return Result<void>::ok();
}

Result<std::optional<WatchStateRecord>>
SqliteWatchStateRepository::findByMediaId(std::int64_t mediaId) const {
    auto stmtRes = db_.prepare(
        "SELECT media_id, position_ms, duration_ms, play_count, completed, last_played_ms "
        "FROM watch_state WHERE media_id = ?1;");
    if (stmtRes.isErr())
        return Result<std::optional<WatchStateRecord>>::err(stmtRes.error());
    auto& s = stmtRes.value();
    if (auto r = s.bindInt64(1, mediaId); r.isErr())
        return Result<std::optional<WatchStateRecord>>::err(r.error());
    auto stepRes = s.step();
    if (stepRes.isErr())
        return Result<std::optional<WatchStateRecord>>::err(stepRes.error());
    if (!stepRes.value())
        return Result<std::optional<WatchStateRecord>>::ok(std::nullopt);
    WatchStateRecord rec;
    rec.mediaId = s.columnInt64(0);
    rec.positionMs = s.columnInt64(1);
    rec.durationMs = s.columnInt64(2);
    rec.playCount = s.columnInt64(3);
    rec.completed = s.columnInt64(4) != 0;
    rec.lastPlayedMs = s.columnInt64(5);
    return Result<std::optional<WatchStateRecord>>::ok(rec);
}

Result<std::vector<WatchStateRecord>> SqliteWatchStateRepository::listRecent(int limit) const {
    auto stmtRes = db_.prepare(
        "SELECT media_id, position_ms, duration_ms, play_count, completed, last_played_ms "
        "FROM watch_state ORDER BY last_played_ms DESC LIMIT ?1;");
    if (stmtRes.isErr())
        return Result<std::vector<WatchStateRecord>>::err(stmtRes.error());
    auto& s = stmtRes.value();
    if (auto r = s.bindInt64(1, limit); r.isErr())
        return Result<std::vector<WatchStateRecord>>::err(r.error());
    std::vector<WatchStateRecord> out;
    while (true) {
        auto stepRes = s.step();
        if (stepRes.isErr())
            return Result<std::vector<WatchStateRecord>>::err(stepRes.error());
        if (!stepRes.value())
            break;
        WatchStateRecord rec;
        rec.mediaId = s.columnInt64(0);
        rec.positionMs = s.columnInt64(1);
        rec.durationMs = s.columnInt64(2);
        rec.playCount = s.columnInt64(3);
        rec.completed = s.columnInt64(4) != 0;
        rec.lastPlayedMs = s.columnInt64(5);
        out.push_back(rec);
    }
    return Result<std::vector<WatchStateRecord>>::ok(std::move(out));
}

Result<void> SqliteWatchStateRepository::clearAll() {
    return db_.execute("DELETE FROM watch_state;");
}

Result<std::int64_t> SqliteBookmarkRepository::add(const BookmarkRecord& bookmark) {
    auto stmtRes = db_.prepare("INSERT INTO bookmark(media_id, position_ms, label, created_at_ms) "
                               "VALUES(?1, ?2, ?3, ?4);");
    if (stmtRes.isErr())
        return Result<std::int64_t>::err(stmtRes.error());
    auto& s = stmtRes.value();
    if (auto r = s.bindInt64(1, bookmark.mediaId); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindInt64(2, bookmark.positionMs); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindText(3, bookmark.label); r.isErr())
        return Result<std::int64_t>::err(r.error());
    if (auto r = s.bindInt64(4, bookmark.createdAtMs); r.isErr())
        return Result<std::int64_t>::err(r.error());
    auto stepRes = s.step();
    if (stepRes.isErr())
        return Result<std::int64_t>::err(stepRes.error());
    return Result<std::int64_t>::ok(db_.lastInsertRowId());
}

Result<std::vector<BookmarkRecord>>
SqliteBookmarkRepository::listForMedia(std::int64_t mediaId) const {
    auto stmtRes = db_.prepare("SELECT id, media_id, position_ms, label, created_at_ms "
                               "FROM bookmark WHERE media_id = ?1 ORDER BY position_ms ASC;");
    if (stmtRes.isErr())
        return Result<std::vector<BookmarkRecord>>::err(stmtRes.error());
    auto& s = stmtRes.value();
    if (auto r = s.bindInt64(1, mediaId); r.isErr())
        return Result<std::vector<BookmarkRecord>>::err(r.error());
    std::vector<BookmarkRecord> out;
    while (true) {
        auto stepRes = s.step();
        if (stepRes.isErr())
            return Result<std::vector<BookmarkRecord>>::err(stepRes.error());
        if (!stepRes.value())
            break;
        BookmarkRecord rec;
        rec.id = s.columnInt64(0);
        rec.mediaId = s.columnInt64(1);
        rec.positionMs = s.columnInt64(2);
        rec.label = s.columnText(3);
        rec.createdAtMs = s.columnInt64(4);
        out.push_back(std::move(rec));
    }
    return Result<std::vector<BookmarkRecord>>::ok(std::move(out));
}

} // namespace aurora::catalog
