#include "aurora/catalog/SqlitePlaylistStore.hpp"

#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <sstream>

namespace aurora::catalog {

using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;

namespace {

std::string trimAscii(std::string_view s) {
    std::size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r')) {
        ++start;
    }
    std::size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r')) {
        --end;
    }
    return std::string(s.substr(start, end - start));
}

} // namespace

Result<std::int64_t> SqlitePlaylistStore::createPlaylist(std::string_view name,
                                                         std::int64_t nowMs) {
    auto stmtRes =
        db_.prepare("INSERT INTO playlist(name, created_at_ms, updated_at_ms) VALUES(?1, ?2, ?3);");
    if (stmtRes.isErr()) {
        return Result<std::int64_t>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    if (auto r = stmt.bindText(1, name); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.bindInt64(2, nowMs); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.bindInt64(3, nowMs); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.step(); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    return Result<std::int64_t>::ok(db_.lastInsertRowId());
}

Result<void> SqlitePlaylistStore::renamePlaylist(std::int64_t playlistId, std::string_view newName,
                                                 std::int64_t nowMs) {
    auto stmtRes = db_.prepare("UPDATE playlist SET name = ?1, updated_at_ms = ?2 WHERE id = ?3;");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    if (auto r = stmt.bindText(1, newName); r.isErr()) {
        return r;
    }
    if (auto r = stmt.bindInt64(2, nowMs); r.isErr()) {
        return r;
    }
    if (auto r = stmt.bindInt64(3, playlistId); r.isErr()) {
        return r;
    }
    auto stepRes = stmt.step();
    if (stepRes.isErr()) {
        return Result<void>::err(stepRes.error());
    }
    return Result<void>::ok();
}

Result<void> SqlitePlaylistStore::deletePlaylist(std::int64_t playlistId) {
    auto stmtRes = db_.prepare("DELETE FROM playlist WHERE id = ?1;");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    if (auto r = stmtRes.value().bindInt64(1, playlistId); r.isErr()) {
        return r;
    }
    auto stepRes = stmtRes.value().step();
    if (stepRes.isErr()) {
        return Result<void>::err(stepRes.error());
    }
    return Result<void>::ok();
}

Result<std::vector<CatalogPlaylistSummary>> SqlitePlaylistStore::listPlaylists() const {
    auto stmtRes =
        db_.prepare("SELECT p.id, p.name, COUNT(pe.id), p.created_at_ms, p.updated_at_ms "
                    "FROM playlist p "
                    "LEFT JOIN playlist_entry pe ON pe.playlist_id = p.id "
                    "GROUP BY p.id "
                    "ORDER BY p.updated_at_ms DESC, p.id ASC;");
    if (stmtRes.isErr()) {
        return Result<std::vector<CatalogPlaylistSummary>>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    std::vector<CatalogPlaylistSummary> out;
    while (true) {
        auto stepRes = stmt.step();
        if (stepRes.isErr()) {
            return Result<std::vector<CatalogPlaylistSummary>>::err(stepRes.error());
        }
        if (!stepRes.value()) {
            break;
        }
        CatalogPlaylistSummary s;
        s.id = stmt.columnInt64(0);
        s.name = stmt.columnText(1);
        s.entryCount = stmt.columnInt64(2);
        s.createdAtMs = stmt.columnInt64(3);
        s.updatedAtMs = stmt.columnInt64(4);
        out.push_back(std::move(s));
    }
    return Result<std::vector<CatalogPlaylistSummary>>::ok(std::move(out));
}

Result<std::int64_t> SqlitePlaylistStore::addEntry(std::int64_t playlistId, std::int64_t mediaId) {
    auto maxStmt = db_.prepare(
        "SELECT COALESCE(MAX(position_index), 0) FROM playlist_entry WHERE playlist_id = ?1;");
    if (maxStmt.isErr()) {
        return Result<std::int64_t>::err(maxStmt.error());
    }
    if (auto r = maxStmt.value().bindInt64(1, playlistId); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    auto maxStep = maxStmt.value().step();
    if (maxStep.isErr()) {
        return Result<std::int64_t>::err(maxStep.error());
    }
    const std::int64_t nextPos = maxStmt.value().columnInt64(0) + kOrderGap;

    auto insStmt = db_.prepare(
        "INSERT INTO playlist_entry(playlist_id, media_id, position_index) VALUES(?1, ?2, ?3);");
    if (insStmt.isErr()) {
        return Result<std::int64_t>::err(insStmt.error());
    }
    if (auto r = insStmt.value().bindInt64(1, playlistId); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = insStmt.value().bindInt64(2, mediaId); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = insStmt.value().bindInt64(3, nextPos); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = insStmt.value().step(); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    return Result<std::int64_t>::ok(db_.lastInsertRowId());
}

Result<void> SqlitePlaylistStore::addEntriesBatch(std::int64_t playlistId,
                                                  const std::vector<std::int64_t>& mediaIds) {
    if (mediaIds.empty()) {
        return Result<void>::ok();
    }
    aurora::persistence::SqliteTransaction tx(db_);
    if (auto r = tx.begin(); r.isErr()) {
        return r;
    }

    auto maxStmt = db_.prepare(
        "SELECT COALESCE(MAX(position_index), 0) FROM playlist_entry WHERE playlist_id = ?1;");
    if (maxStmt.isErr()) {
        return Result<void>::err(maxStmt.error());
    }
    if (auto r = maxStmt.value().bindInt64(1, playlistId); r.isErr()) {
        return r;
    }
    if (auto r = maxStmt.value().step(); r.isErr()) {
        return Result<void>::err(r.error());
    }
    std::int64_t pos = maxStmt.value().columnInt64(0);

    auto insStmt = db_.prepare(
        "INSERT INTO playlist_entry(playlist_id, media_id, position_index) VALUES(?1, ?2, ?3);");
    if (insStmt.isErr()) {
        return Result<void>::err(insStmt.error());
    }
    for (std::int64_t mediaId : mediaIds) {
        pos += kOrderGap;
        if (auto r = insStmt.value().reset(); r.isErr()) {
            return r;
        }
        if (auto r = insStmt.value().bindInt64(1, playlistId); r.isErr()) {
            return r;
        }
        if (auto r = insStmt.value().bindInt64(2, mediaId); r.isErr()) {
            return r;
        }
        if (auto r = insStmt.value().bindInt64(3, pos); r.isErr()) {
            return r;
        }
        if (auto r = insStmt.value().step(); r.isErr()) {
            return Result<void>::err(r.error());
        }
    }
    return tx.commit();
}

Result<void> SqlitePlaylistStore::removeEntry(std::int64_t entryId) {
    auto stmtRes = db_.prepare("DELETE FROM playlist_entry WHERE id = ?1;");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    if (auto r = stmtRes.value().bindInt64(1, entryId); r.isErr()) {
        return r;
    }
    auto stepRes = stmtRes.value().step();
    if (stepRes.isErr()) {
        return Result<void>::err(stepRes.error());
    }
    return Result<void>::ok();
}

Result<void> SqlitePlaylistStore::compactOrderLocked(std::int64_t playlistId) {
    auto selStmt = db_.prepare("SELECT id FROM playlist_entry WHERE playlist_id = ?1 ORDER BY "
                               "position_index ASC, id ASC;");
    if (selStmt.isErr()) {
        return Result<void>::err(selStmt.error());
    }
    if (auto r = selStmt.value().bindInt64(1, playlistId); r.isErr()) {
        return r;
    }
    std::vector<std::int64_t> ids;
    while (true) {
        auto stepRes = selStmt.value().step();
        if (stepRes.isErr()) {
            return Result<void>::err(stepRes.error());
        }
        if (!stepRes.value()) {
            break;
        }
        ids.push_back(selStmt.value().columnInt64(0));
    }

    auto updStmt = db_.prepare("UPDATE playlist_entry SET position_index = ?1 WHERE id = ?2;");
    if (updStmt.isErr()) {
        return Result<void>::err(updStmt.error());
    }
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const std::int64_t newPos = static_cast<std::int64_t>(i + 1) * kOrderGap;
        if (auto r = updStmt.value().reset(); r.isErr()) {
            return r;
        }
        if (auto r = updStmt.value().bindInt64(1, newPos); r.isErr()) {
            return r;
        }
        if (auto r = updStmt.value().bindInt64(2, ids[i]); r.isErr()) {
            return r;
        }
        if (auto r = updStmt.value().step(); r.isErr()) {
            return Result<void>::err(r.error());
        }
    }
    return Result<void>::ok();
}

Result<void> SqlitePlaylistStore::moveEntry(std::int64_t playlistId, std::int64_t entryId,
                                            std::size_t targetIndex) {
    aurora::persistence::SqliteTransaction tx(db_);
    if (auto r = tx.begin(); r.isErr()) {
        return r;
    }

    auto selStmt =
        db_.prepare("SELECT id, position_index FROM playlist_entry WHERE playlist_id = ?1 "
                    "ORDER BY position_index ASC, id ASC;");
    if (selStmt.isErr()) {
        return Result<void>::err(selStmt.error());
    }
    if (auto r = selStmt.value().bindInt64(1, playlistId); r.isErr()) {
        return r;
    }

    struct RowPos {
        std::int64_t id;
        std::int64_t pos;
    };
    std::vector<RowPos> others;
    bool found = false;
    while (true) {
        auto stepRes = selStmt.value().step();
        if (stepRes.isErr()) {
            return Result<void>::err(stepRes.error());
        }
        if (!stepRes.value()) {
            break;
        }
        const std::int64_t id = selStmt.value().columnInt64(0);
        const std::int64_t pos = selStmt.value().columnInt64(1);
        if (id == entryId) {
            found = true;
        } else {
            others.push_back(RowPos{id, pos});
        }
    }
    if (!found) {
        return Result<void>::err(Error{ErrorCode::FileNotFound, "Playlist entry not found"});
    }

    const std::size_t clampedTarget = std::min(targetIndex, others.size());
    std::int64_t newPos = kOrderGap;
    bool needsCompact = false;
    if (others.empty()) {
        newPos = kOrderGap;
    } else if (clampedTarget == 0) {
        if (others.front().pos > 2) {
            newPos = others.front().pos / 2;
        } else {
            needsCompact = true;
        }
    } else if (clampedTarget == others.size()) {
        newPos = others.back().pos + kOrderGap;
    } else {
        const std::int64_t prevPos = others[clampedTarget - 1].pos;
        const std::int64_t nextPos = others[clampedTarget].pos;
        if (nextPos - prevPos >= 2) {
            newPos = prevPos + (nextPos - prevPos) / 2;
        } else {
            needsCompact = true;
        }
    }

    if (needsCompact) {
        if (auto cr = compactOrderLocked(playlistId); cr.isErr()) {
            return cr;
        }
        // Recompute after compaction: every item in others now has index (i+1)*kOrderGap
        // (except the moved entry was compacted too, so place it cleanly in the compacted list).
        if (clampedTarget == 0) {
            newPos = kOrderGap / 2;
        } else if (clampedTarget == others.size()) {
            newPos = static_cast<std::int64_t>(others.size() + 2) * kOrderGap;
        } else {
            // Find the position of the neighbor in the compacted sequence.
            const std::int64_t neighborBase =
                static_cast<std::int64_t>(clampedTarget + 1) * kOrderGap;
            newPos = neighborBase - (kOrderGap / 2);
        }
    }

    auto updStmt = db_.prepare("UPDATE playlist_entry SET position_index = ?1 WHERE id = ?2;");
    if (updStmt.isErr()) {
        return Result<void>::err(updStmt.error());
    }
    if (auto r = updStmt.value().bindInt64(1, newPos); r.isErr()) {
        return r;
    }
    if (auto r = updStmt.value().bindInt64(2, entryId); r.isErr()) {
        return r;
    }
    if (auto r = updStmt.value().step(); r.isErr()) {
        return Result<void>::err(r.error());
    }
    return tx.commit();
}

Result<std::vector<CatalogPlaylistEntry>>
SqlitePlaylistStore::listEntries(std::int64_t playlistId) const {
    auto stmtRes =
        db_.prepare("SELECT pe.id, pe.playlist_id, pe.media_id, pe.position_index, "
                    "m.locator_value, COALESCE(md.title, ''), COALESCE(md.duration_ms, 0), "
                    "CASE WHEN m.tombstone_at_ms IS NULL THEN 1 ELSE 0 END "
                    "FROM playlist_entry pe "
                    "INNER JOIN media_item m ON m.id = pe.media_id "
                    "LEFT JOIN metadata md ON md.media_id = m.id "
                    "WHERE pe.playlist_id = ?1 "
                    "ORDER BY pe.position_index ASC, pe.id ASC;");
    if (stmtRes.isErr()) {
        return Result<std::vector<CatalogPlaylistEntry>>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    if (auto r = stmt.bindInt64(1, playlistId); r.isErr()) {
        return Result<std::vector<CatalogPlaylistEntry>>::err(r.error());
    }
    std::vector<CatalogPlaylistEntry> out;
    while (true) {
        auto stepRes = stmt.step();
        if (stepRes.isErr()) {
            return Result<std::vector<CatalogPlaylistEntry>>::err(stepRes.error());
        }
        if (!stepRes.value()) {
            break;
        }
        CatalogPlaylistEntry e;
        e.entryId = stmt.columnInt64(0);
        e.playlistId = stmt.columnInt64(1);
        e.mediaId = stmt.columnInt64(2);
        e.positionIndex = stmt.columnInt64(3);
        e.locatorValue = stmt.columnText(4);
        e.title = stmt.columnText(5);
        e.durationMs = stmt.columnInt64(6);
        e.isAvailable = stmt.columnInt64(7) != 0;
        out.push_back(std::move(e));
    }
    return Result<std::vector<CatalogPlaylistEntry>>::ok(std::move(out));
}

Result<std::int64_t> SqlitePlaylistStore::createSmartPlaylist(std::string_view name,
                                                              std::string_view filterJson,
                                                              std::int64_t nowMs) {
    auto stmtRes =
        db_.prepare("INSERT INTO smart_playlist(name, filter_json, created_at_ms, updated_at_ms) "
                    "VALUES(?1, ?2, ?3, ?4);");
    if (stmtRes.isErr()) {
        return Result<std::int64_t>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    if (auto r = stmt.bindText(1, name); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.bindText(2, filterJson); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.bindInt64(3, nowMs); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.bindInt64(4, nowMs); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    if (auto r = stmt.step(); r.isErr()) {
        return Result<std::int64_t>::err(r.error());
    }
    return Result<std::int64_t>::ok(db_.lastInsertRowId());
}

Result<std::vector<SmartPlaylistRecord>> SqlitePlaylistStore::listSmartPlaylists() const {
    auto stmtRes = db_.prepare("SELECT id, name, filter_json, created_at_ms, updated_at_ms "
                               "FROM smart_playlist ORDER BY id ASC;");
    if (stmtRes.isErr()) {
        return Result<std::vector<SmartPlaylistRecord>>::err(stmtRes.error());
    }
    auto& stmt = stmtRes.value();
    std::vector<SmartPlaylistRecord> out;
    while (true) {
        auto stepRes = stmt.step();
        if (stepRes.isErr()) {
            return Result<std::vector<SmartPlaylistRecord>>::err(stepRes.error());
        }
        if (!stepRes.value()) {
            break;
        }
        SmartPlaylistRecord r;
        r.id = stmt.columnInt64(0);
        r.name = stmt.columnText(1);
        r.filterJson = stmt.columnText(2);
        r.createdAtMs = stmt.columnInt64(3);
        r.updatedAtMs = stmt.columnInt64(4);
        out.push_back(std::move(r));
    }
    return Result<std::vector<SmartPlaylistRecord>>::ok(std::move(out));
}

Result<void> SqlitePlaylistStore::deleteSmartPlaylist(std::int64_t smartPlaylistId) {
    auto stmtRes = db_.prepare("DELETE FROM smart_playlist WHERE id = ?1;");
    if (stmtRes.isErr()) {
        return Result<void>::err(stmtRes.error());
    }
    if (auto r = stmtRes.value().bindInt64(1, smartPlaylistId); r.isErr()) {
        return r;
    }
    auto stepRes = stmtRes.value().step();
    if (stepRes.isErr()) {
        return Result<void>::err(stepRes.error());
    }
    return Result<void>::ok();
}

Result<void> SqlitePlaylistStore::saveQueueState(const SavedQueueState& state) {
    aurora::persistence::SqliteTransaction tx(db_);
    if (auto r = tx.begin(); r.isErr()) {
        return r;
    }

    auto stateStmt =
        db_.prepare("INSERT INTO saved_queue_state(id, active_index, position_ms, updated_at_ms) "
                    "VALUES(1, ?1, ?2, ?3) "
                    "ON CONFLICT(id) DO UPDATE SET "
                    "active_index = excluded.active_index, "
                    "position_ms = excluded.position_ms, "
                    "updated_at_ms = excluded.updated_at_ms;");
    if (stateStmt.isErr()) {
        return Result<void>::err(stateStmt.error());
    }
    if (auto r = stateStmt.value().bindInt64(1, state.activeIndex); r.isErr()) {
        return r;
    }
    if (auto r = stateStmt.value().bindInt64(2, state.positionMs); r.isErr()) {
        return r;
    }
    if (auto r = stateStmt.value().bindInt64(3, state.updatedAtMs); r.isErr()) {
        return r;
    }
    if (auto r = stateStmt.value().step(); r.isErr()) {
        return Result<void>::err(r.error());
    }

    if (auto r = db_.execute("DELETE FROM saved_queue_entry;"); r.isErr()) {
        return r;
    }

    auto insEntry =
        db_.prepare("INSERT INTO saved_queue_entry(media_id, locator_value, locator_hash, title, "
                    "position_index) "
                    "VALUES(?1, ?2, ?3, ?4, ?5);");
    if (insEntry.isErr()) {
        return Result<void>::err(insEntry.error());
    }
    for (std::size_t i = 0; i < state.entries.size(); ++i) {
        const auto& e = state.entries[i];
        if (auto r = insEntry.value().reset(); r.isErr()) {
            return r;
        }
        if (e.mediaId.has_value()) {
            if (auto r = insEntry.value().bindInt64(1, *e.mediaId); r.isErr()) {
                return r;
            }
        } else {
            if (auto r = insEntry.value().bindNull(1); r.isErr()) {
                return r;
            }
        }
        if (auto r = insEntry.value().bindText(2, e.locatorValue); r.isErr()) {
            return r;
        }
        if (auto r = insEntry.value().bindText(3, e.locatorHash); r.isErr()) {
            return r;
        }
        if (auto r = insEntry.value().bindText(4, e.title); r.isErr()) {
            return r;
        }
        if (auto r = insEntry.value().bindInt64(5, static_cast<std::int64_t>(i)); r.isErr()) {
            return r;
        }
        if (auto r = insEntry.value().step(); r.isErr()) {
            return Result<void>::err(r.error());
        }
    }
    return tx.commit();
}

Result<SavedQueueState> SqlitePlaylistStore::restoreQueueState() const {
    SavedQueueState out;
    auto stateStmt = db_.prepare(
        "SELECT active_index, position_ms, updated_at_ms FROM saved_queue_state WHERE id = 1;");
    if (stateStmt.isErr()) {
        return Result<SavedQueueState>::err(stateStmt.error());
    }
    auto stateStep = stateStmt.value().step();
    if (stateStep.isErr()) {
        return Result<SavedQueueState>::err(stateStep.error());
    }
    if (stateStep.value()) {
        out.activeIndex = stateStmt.value().columnInt64(0);
        out.positionMs = stateStmt.value().columnInt64(1);
        out.updatedAtMs = stateStmt.value().columnInt64(2);
    }

    auto entryStmt =
        db_.prepare("SELECT sqe.media_id, sqe.locator_value, sqe.locator_hash, sqe.title, "
                    "CASE WHEN m.id IS NOT NULL AND m.tombstone_at_ms IS NULL THEN 1 ELSE 0 END "
                    "FROM saved_queue_entry sqe "
                    "LEFT JOIN media_item m ON m.id = sqe.media_id "
                    "ORDER BY sqe.position_index ASC, sqe.id ASC;");
    if (entryStmt.isErr()) {
        return Result<SavedQueueState>::err(entryStmt.error());
    }
    while (true) {
        auto stepRes = entryStmt.value().step();
        if (stepRes.isErr()) {
            return Result<SavedQueueState>::err(stepRes.error());
        }
        if (!stepRes.value()) {
            break;
        }
        SavedQueueEntry e;
        if (!entryStmt.value().isNull(0)) {
            e.mediaId = entryStmt.value().columnInt64(0);
        }
        e.locatorValue = entryStmt.value().columnText(1);
        e.locatorHash = entryStmt.value().columnText(2);
        e.title = entryStmt.value().columnText(3);
        e.isAvailable = entryStmt.value().columnInt64(4) != 0;
        out.entries.push_back(std::move(e));
    }
    return Result<SavedQueueState>::ok(std::move(out));
}

Result<std::string> SqlitePlaylistStore::exportPlaylistToM3u(std::int64_t playlistId) const {
    auto entriesRes = listEntries(playlistId);
    if (entriesRes.isErr()) {
        return Result<std::string>::err(entriesRes.error());
    }
    std::ostringstream oss;
    oss << "#EXTM3U\n";
    for (const auto& entry : entriesRes.value()) {
        const std::int64_t secs = entry.durationMs > 0 ? (entry.durationMs / 1000) : -1;
        const std::string& label = entry.title.empty() ? entry.locatorValue : entry.title;
        oss << "#EXTINF:" << secs << "," << label << "\n" << entry.locatorValue << "\n";
    }
    return Result<std::string>::ok(oss.str());
}

Result<int> SqlitePlaylistStore::importM3uIntoPlaylist(std::int64_t playlistId,
                                                       std::string_view m3uContent,
                                                       std::int64_t nowMs) {
    aurora::persistence::SqliteTransaction tx(db_);
    if (auto r = tx.begin(); r.isErr()) {
        return Result<int>::err(r.error());
    }

    std::istringstream iss{std::string(m3uContent)};
    std::string line;
    std::string pendingTitle;
    std::vector<std::int64_t> mediaIds;

    auto findByLocator = db_.prepare("SELECT id FROM media_item WHERE locator_value = ?1 LIMIT 1;");
    if (findByLocator.isErr()) {
        return Result<int>::err(findByLocator.error());
    }
    SqliteMediaRepository mediaRepo(db_);

    while (std::getline(iss, line)) {
        const std::string trimmed = trimAscii(line);
        if (trimmed.empty()) {
            continue;
        }
        if (trimmed.rfind("#EXTINF:", 0) == 0) {
            const auto comma = trimmed.find(',');
            if (comma != std::string::npos) {
                pendingTitle = trimAscii(std::string_view(trimmed).substr(comma + 1));
            }
            continue;
        }
        if (trimmed[0] == '#') {
            continue;
        }

        if (auto r = findByLocator.value().reset(); r.isErr()) {
            return Result<int>::err(r.error());
        }
        if (auto r = findByLocator.value().bindText(1, trimmed); r.isErr()) {
            return Result<int>::err(r.error());
        }
        auto stepRes = findByLocator.value().step();
        if (stepRes.isErr()) {
            return Result<int>::err(stepRes.error());
        }

        std::int64_t mediaId = 0;
        if (stepRes.value()) {
            mediaId = findByLocator.value().columnInt64(0);
        } else {
            MediaItemRecord item;
            item.locatorKind = 0;
            item.locatorValue = trimmed;
            item.locatorHash = "m3u:" + trimmed;
            item.createdAtMs = nowMs;
            item.updatedAtMs = nowMs;
            auto insRes = mediaRepo.upsert(item);
            if (insRes.isErr()) {
                return Result<int>::err(insRes.error());
            }
            mediaId = insRes.value();
            if (!pendingTitle.empty()) {
                MediaMetadataRecord meta;
                meta.mediaId = mediaId;
                meta.title = pendingTitle;
                meta.extractedAtMs = nowMs;
                if (auto mr = mediaRepo.upsertMetadata(meta); mr.isErr()) {
                    return Result<int>::err(mr.error());
                }
            }
        }
        mediaIds.push_back(mediaId);
        pendingTitle.clear();
    }

    if (auto cr = tx.commit(); cr.isErr()) {
        return Result<int>::err(cr.error());
    }
    if (auto ar = addEntriesBatch(playlistId, mediaIds); ar.isErr()) {
        return Result<int>::err(ar.error());
    }
    return Result<int>::ok(static_cast<int>(mediaIds.size()));
}

} // namespace aurora::catalog
