#include "aurora/catalog/WatchHistoryService.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>

namespace aurora::catalog {

using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;

namespace {

CatalogMediaKind mediaKindFromInt(int value) noexcept {
    switch (value) {
    case 1:
        return CatalogMediaKind::Video;
    case 2:
        return CatalogMediaKind::Audio;
    default:
        return CatalogMediaKind::Unknown;
    }
}

LibraryWatchItem readJoinedRow(aurora::persistence::SqliteStatement& stmt, bool expectWatchState) {
    LibraryWatchItem row;
    row.item.id = stmt.columnInt64(0);
    if (!stmt.isNull(1)) {
        row.item.rootId = stmt.columnInt64(1);
    }
    row.item.locatorKind = static_cast<std::int32_t>(stmt.columnInt64(2));
    row.item.locatorValue = stmt.columnText(3);
    row.item.locatorHash = stmt.columnText(4);
    row.item.relativePath = stmt.columnText(5);
    row.item.fileSizeBytes = stmt.columnInt64(6);
    row.item.mtimeMs = stmt.columnInt64(7);
    row.item.mediaKind = mediaKindFromInt(static_cast<int>(stmt.columnInt64(8)));
    if (!stmt.isNull(9)) {
        row.item.tombstoneAtMs = stmt.columnInt64(9);
    }
    row.item.createdAtMs = stmt.columnInt64(10);
    row.item.updatedAtMs = stmt.columnInt64(11);

    row.metadata.mediaId = row.item.id;
    row.metadata.title = stmt.columnText(12);
    row.metadata.artist = stmt.columnText(13);
    row.metadata.album = stmt.columnText(14);
    row.metadata.durationMs = stmt.columnInt64(15);
    row.metadata.videoCodec = stmt.columnText(16);
    row.metadata.audioCodec = stmt.columnText(17);
    row.metadata.width = static_cast<std::int32_t>(stmt.columnInt64(18));
    row.metadata.height = static_cast<std::int32_t>(stmt.columnInt64(19));

    if (expectWatchState || !stmt.isNull(20)) {
        WatchStateRecord ws;
        ws.mediaId = row.item.id;
        ws.positionMs = stmt.columnInt64(20);
        ws.durationMs = stmt.columnInt64(21);
        ws.playCount = stmt.columnInt64(22);
        ws.completed = stmt.columnInt64(23) != 0;
        ws.lastPlayedMs = stmt.columnInt64(24);
        row.watchState = ws;
    }
    return row;
}

} // namespace

WatchHistoryService::WatchHistoryService(aurora::persistence::SqliteDatabase& db,
                                         WatchHistoryConfig config)
    : db_(db), config_(config) {}

void WatchHistoryService::setHistoryEnabled(bool enabled) noexcept {
    config_.historyEnabled = enabled;
    if (!enabled) {
        pending_.clear();
    }
}

bool WatchHistoryService::historyEnabled() const noexcept {
    return config_.historyEnabled;
}

void WatchHistoryService::setConfig(const WatchHistoryConfig& config) noexcept {
    config_ = config;
    if (!config_.historyEnabled) {
        pending_.clear();
    }
}

const WatchHistoryConfig& WatchHistoryService::config() const noexcept {
    return config_;
}

Result<ResumeEvaluation> WatchHistoryService::evaluateResume(std::int64_t mediaId) const {
    auto stmtRes = db_.prepare(
        "SELECT position_ms, duration_ms, completed FROM watch_state WHERE media_id = ?1;");
    if (stmtRes.isErr()) {
        return Result<ResumeEvaluation>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    if (auto bindRes = stmt.bindInt64(1, mediaId); bindRes.isErr()) {
        return Result<ResumeEvaluation>::err(bindRes.error());
    }
    auto stepRes = stmt.step();
    if (stepRes.isErr()) {
        return Result<ResumeEvaluation>::err(stepRes.error());
    }
    ResumeEvaluation eval;
    if (!stepRes.value()) {
        return Result<ResumeEvaluation>::ok(eval);
    }

    const std::int64_t posMs = stmt.columnInt64(0);
    const std::int64_t durMs = stmt.columnInt64(1);
    const bool completed = stmt.columnInt64(2) != 0;
    eval.completed = completed;

    if (completed || durMs <= 0 || posMs <= 0) {
        return Result<ResumeEvaluation>::ok(eval);
    }
    const double pct = (static_cast<double>(posMs) * 100.0) / static_cast<double>(durMs);
    if (pct >= config_.resumeMinPercent && pct < config_.autoCompletePercent) {
        eval.eligible = true;
        eval.resumePositionMs = posMs;
    }
    return Result<ResumeEvaluation>::ok(eval);
}

Result<void> WatchHistoryService::recordProgress(std::int64_t mediaId, std::int64_t positionMs,
                                                 std::int64_t durationMs, std::int64_t nowMs,
                                                 bool forceFlush) {
    if (!config_.historyEnabled) {
        return Result<void>::ok();
    }

    const std::int64_t clampedPos = std::max<std::int64_t>(0, positionMs);
    bool completed = false;
    if (durationMs > 0) {
        const double pct =
            (static_cast<double>(clampedPos) * 100.0) / static_cast<double>(durationMs);
        if (pct >= config_.autoCompletePercent) {
            completed = true;
        }
    }

    if (forceFlush || completed) {
        pending_.erase(mediaId);
        lastPersistedAtMs_[mediaId] = nowMs;
        return writeWatchState(mediaId, clampedPos, durationMs, completed, nowMs, completed);
    }

    const auto it = lastPersistedAtMs_.find(mediaId);
    if (it == lastPersistedAtMs_.end() || (nowMs - it->second) >= config_.persistThrottleMs) {
        pending_.erase(mediaId);
        lastPersistedAtMs_[mediaId] = nowMs;
        return writeWatchState(mediaId, clampedPos, durationMs, false, nowMs, false);
    }

    pending_[mediaId] = PendingProgress{clampedPos, durationMs, nowMs, false};
    return Result<void>::ok();
}

Result<void> WatchHistoryService::flushPending(std::int64_t nowMs) {
    if (!config_.historyEnabled) {
        pending_.clear();
        return Result<void>::ok();
    }
    if (pending_.empty()) {
        return Result<void>::ok();
    }
    aurora::persistence::SqliteTransaction tx(db_);
    if (auto txRes = tx.begin(); txRes.isErr()) {
        return txRes;
    }
    for (const auto& [mediaId, prog] : pending_) {
        auto writeRes = writeWatchState(mediaId, prog.positionMs, prog.durationMs, prog.completed,
                                        std::max(nowMs, prog.lastEventMs), false);
        if (writeRes.isErr()) {
            return writeRes;
        }
        lastPersistedAtMs_[mediaId] = std::max(nowMs, prog.lastEventMs);
    }
    pending_.clear();
    return tx.commit();
}

Result<void> WatchHistoryService::markWatched(std::int64_t mediaId, std::int64_t durationMs,
                                              std::int64_t nowMs) {
    if (!config_.historyEnabled) {
        return Result<void>::ok();
    }
    pending_.erase(mediaId);
    lastPersistedAtMs_[mediaId] = nowMs;
    return writeWatchState(mediaId, durationMs, durationMs, true, nowMs, true);
}

Result<void> WatchHistoryService::markUnwatched(std::int64_t mediaId) {
    pending_.erase(mediaId);
    auto stmtRes =
        db_.prepare("UPDATE watch_state SET position_ms = 0, completed = 0 WHERE media_id = ?1;");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    if (auto bindRes = stmtRes.value().bindInt64(1, mediaId); bindRes.isErr()) {
        return Result<void>::err(bindRes.error());
    }
    auto stepRes = stmtRes.value().step();
    if (stepRes.isErr()) {
        return Result<void>::err(stepRes.error());
    }
    return Result<void>::ok();
}

Result<int>
WatchHistoryService::migrateLegacyRecents(const std::vector<LegacyRecentEntry>& entries) {
    if (!config_.historyEnabled) {
        return Result<int>::ok(0);
    }

    aurora::persistence::SqliteTransaction tx(db_);
    if (auto txRes = tx.begin(); txRes.isErr()) {
        return Result<int>::err(txRes.error());
    }

    SqliteMediaRepository mediaRepo(db_);
    int migrated = 0;
    for (const auto& entry : entries) {
        if (entry.locatorHash.empty()) {
            continue;
        }
        auto existingMedia = mediaRepo.findByLocatorHash(entry.locatorHash);
        if (existingMedia.isErr()) {
            return Result<int>::err(existingMedia.error());
        }
        std::int64_t mediaId = 0;
        if (existingMedia.value().has_value()) {
            mediaId = existingMedia.value()->id;
        } else {
            MediaItemRecord item;
            item.locatorKind = 0;
            item.locatorValue = entry.locatorValue;
            item.locatorHash = entry.locatorHash;
            item.mediaKind = entry.mediaKind;
            item.createdAtMs = entry.lastPlayedEpochMs;
            item.updatedAtMs = entry.lastPlayedEpochMs;
            auto insRes = mediaRepo.upsert(item);
            if (insRes.isErr()) {
                return Result<int>::err(insRes.error());
            }
            mediaId = insRes.value();

            if (!entry.title.empty() || entry.durationMs > 0) {
                MediaMetadataRecord meta;
                meta.mediaId = mediaId;
                meta.title = entry.title;
                meta.durationMs = entry.durationMs;
                meta.extractedAtMs = entry.lastPlayedEpochMs;
                if (auto metaRes = mediaRepo.upsertMetadata(meta); metaRes.isErr()) {
                    return Result<int>::err(metaRes.error());
                }
            }
        }

        const bool completed =
            entry.durationMs > 0 && (static_cast<double>(entry.resumePositionMs) * 100.0) /
                                            static_cast<double>(entry.durationMs) >=
                                        config_.autoCompletePercent;
        auto writeRes = writeWatchState(mediaId, entry.resumePositionMs, entry.durationMs,
                                        completed, entry.lastPlayedEpochMs, false);
        if (writeRes.isErr()) {
            return Result<int>::err(writeRes.error());
        }
        ++migrated;
    }

    auto commitRes = tx.commit();
    if (commitRes.isErr()) {
        return Result<int>::err(commitRes.error());
    }
    return Result<int>::ok(migrated);
}

Result<void> WatchHistoryService::clearItem(std::int64_t mediaId) {
    pending_.erase(mediaId);
    lastPersistedAtMs_.erase(mediaId);
    auto stmtRes = db_.prepare("DELETE FROM watch_state WHERE media_id = ?1;");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    if (auto bindRes = stmtRes.value().bindInt64(1, mediaId); bindRes.isErr()) {
        return Result<void>::err(bindRes.error());
    }
    auto stepRes = stmtRes.value().step();
    if (stepRes.isErr()) {
        return Result<void>::err(stepRes.error());
    }
    return Result<void>::ok();
}

Result<void> WatchHistoryService::clearRoot(std::int64_t rootId) {
    pending_.clear();
    auto stmtRes = db_.prepare("DELETE FROM watch_state WHERE media_id IN (SELECT id FROM "
                               "media_item WHERE root_id = ?1);");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    if (auto bindRes = stmtRes.value().bindInt64(1, rootId); bindRes.isErr()) {
        return Result<void>::err(bindRes.error());
    }
    auto stepRes = stmtRes.value().step();
    if (stepRes.isErr()) {
        return Result<void>::err(stepRes.error());
    }
    return Result<void>::ok();
}

Result<void> WatchHistoryService::clearAll() {
    pending_.clear();
    lastPersistedAtMs_.clear();
    return db_.execute("DELETE FROM watch_state;");
}

Result<std::vector<LibraryWatchItem>>
WatchHistoryService::listLibraryWithWatchState(int limit, int offset) const {
    auto stmtRes = db_.prepare(
        "SELECT m.id, m.root_id, m.locator_kind, m.locator_value, m.locator_hash, "
        "m.relative_path, m.file_size_bytes, m.mtime_ms, m.media_kind, m.tombstone_at_ms, "
        "m.created_at_ms, m.updated_at_ms, "
        "COALESCE(md.title, ''), COALESCE(md.artist, ''), COALESCE(md.album, ''), "
        "COALESCE(md.duration_ms, 0), COALESCE(md.video_codec, ''), COALESCE(md.audio_codec, ''), "
        "COALESCE(md.width, 0), COALESCE(md.height, 0), "
        "ws.position_ms, ws.duration_ms, ws.play_count, ws.completed, ws.last_played_ms "
        "FROM media_item m "
        "LEFT JOIN metadata md ON md.media_id = m.id "
        "LEFT JOIN watch_state ws ON ws.media_id = m.id "
        "WHERE m.tombstone_at_ms IS NULL "
        "ORDER BY m.id ASC LIMIT ?1 OFFSET ?2;");
    if (stmtRes.isErr()) {
        return Result<std::vector<LibraryWatchItem>>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    if (auto b1 = stmt.bindInt64(1, limit); b1.isErr()) {
        return Result<std::vector<LibraryWatchItem>>::err(b1.error());
    }
    if (auto b2 = stmt.bindInt64(2, offset); b2.isErr()) {
        return Result<std::vector<LibraryWatchItem>>::err(b2.error());
    }
    std::vector<LibraryWatchItem> results;
    while (true) {
        auto stepRes = stmt.step();
        if (stepRes.isErr()) {
            return Result<std::vector<LibraryWatchItem>>::err(stepRes.error());
        }
        if (!stepRes.value()) {
            break;
        }
        results.push_back(readJoinedRow(stmt, false));
    }
    return Result<std::vector<LibraryWatchItem>>::ok(std::move(results));
}

Result<std::vector<LibraryWatchItem>> WatchHistoryService::listRecentWatched(int limit) const {
    auto stmtRes = db_.prepare(
        "SELECT m.id, m.root_id, m.locator_kind, m.locator_value, m.locator_hash, "
        "m.relative_path, m.file_size_bytes, m.mtime_ms, m.media_kind, m.tombstone_at_ms, "
        "m.created_at_ms, m.updated_at_ms, "
        "COALESCE(md.title, ''), COALESCE(md.artist, ''), COALESCE(md.album, ''), "
        "COALESCE(md.duration_ms, 0), COALESCE(md.video_codec, ''), COALESCE(md.audio_codec, ''), "
        "COALESCE(md.width, 0), COALESCE(md.height, 0), "
        "ws.position_ms, ws.duration_ms, ws.play_count, ws.completed, ws.last_played_ms "
        "FROM watch_state ws "
        "INNER JOIN media_item m ON m.id = ws.media_id "
        "LEFT JOIN metadata md ON md.media_id = m.id "
        "WHERE m.tombstone_at_ms IS NULL "
        "ORDER BY ws.last_played_ms DESC LIMIT ?1;");
    if (stmtRes.isErr()) {
        return Result<std::vector<LibraryWatchItem>>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    if (auto b1 = stmt.bindInt64(1, limit); b1.isErr()) {
        return Result<std::vector<LibraryWatchItem>>::err(b1.error());
    }
    std::vector<LibraryWatchItem> results;
    while (true) {
        auto stepRes = stmt.step();
        if (stepRes.isErr()) {
            return Result<std::vector<LibraryWatchItem>>::err(stepRes.error());
        }
        if (!stepRes.value()) {
            break;
        }
        results.push_back(readJoinedRow(stmt, true));
    }
    return Result<std::vector<LibraryWatchItem>>::ok(std::move(results));
}

Result<void> WatchHistoryService::writeWatchState(std::int64_t mediaId, std::int64_t positionMs,
                                                  std::int64_t durationMs, bool completed,
                                                  std::int64_t nowMs, bool incrementPlayCount) {
    auto stmtRes = db_.prepare(
        "INSERT INTO watch_state(media_id, position_ms, duration_ms, play_count, completed, "
        "last_played_ms) "
        "VALUES(?1, ?2, ?3, ?4, ?5, ?6) "
        "ON CONFLICT(media_id) DO UPDATE SET "
        "position_ms = excluded.position_ms, "
        "duration_ms = excluded.duration_ms, "
        "play_count = watch_state.play_count + ?4, "
        "completed = excluded.completed, "
        "last_played_ms = excluded.last_played_ms;");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    if (auto r = stmt.bindInt64(1, mediaId); r.isErr()) {
        return r;
    }
    if (auto r = stmt.bindInt64(2, positionMs); r.isErr()) {
        return r;
    }
    if (auto r = stmt.bindInt64(3, durationMs); r.isErr()) {
        return r;
    }
    if (auto r = stmt.bindInt64(4, incrementPlayCount ? 1 : 0); r.isErr()) {
        return r;
    }
    if (auto r = stmt.bindInt64(5, completed ? 1 : 0); r.isErr()) {
        return r;
    }
    if (auto r = stmt.bindInt64(6, nowMs); r.isErr()) {
        return r;
    }
    auto stepRes = stmt.step();
    if (stepRes.isErr()) {
        return Result<void>::err(stepRes.error());
    }
    return Result<void>::ok();
}

} // namespace aurora::catalog
