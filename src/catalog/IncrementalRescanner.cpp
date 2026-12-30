#include "aurora/catalog/IncrementalRescanner.hpp"

#include <unordered_map>
#include <unordered_set>

namespace aurora::catalog {
namespace {

std::string computeLocatorHash(std::int64_t rootId, std::string_view relPath) {
    std::uint64_t h = 14695981039346656037ULL;
    const std::string key = std::to_string(rootId) + ":" + std::string(relPath);
    for (const char c : key) {
        h ^= static_cast<unsigned char>(c);
        h *= 1099511628211ULL;
    }
    return std::to_string(h);
}

std::string fingerprintKey(std::int64_t sizeBytes, std::int64_t mtimeMs,
                           std::string_view partialHash) {
    return std::to_string(sizeBytes) + "|" + std::to_string(mtimeMs) + "|" +
           std::string(partialHash);
}

} // namespace

IncrementalRescanner::IncrementalRescanner(aurora::persistence::SqliteDatabase& db,
                                           IRootPathValidator& validator, IChangeWatcher* watcher,
                                           IMetadataExtractor* extractor)
    : db_(db), validator_(validator), watcher_(watcher), extractor_(extractor) {}

RescanStats IncrementalRescanner::rescanRoot(std::int64_t rootId, std::string_view rootUri,
                                             const std::vector<RescanEntry>& currentFiles,
                                             std::int64_t nowMs, const RescanConfig& config) {
    RescanStats stats;
    if (!libraryActive_) {
        return stats;
    }
    if (!validator_.existsAndReadable(rootUri)) {
        // Removable media unavailable: do NOT tombstone existing entries!
        stats.skippedUnavailableRoot = true;
        return stats;
    }

    // Load existing non-tombstoned items for this root.
    struct ExistingRow {
        std::int64_t id{0};
        std::string relPath;
        std::int64_t sizeBytes{0};
        std::int64_t mtimeMs{0};
        std::string partialHash;
    };
    std::unordered_map<std::string, ExistingRow> byRelPath;
    {
        auto stmtRes =
            db_.prepare("SELECT id, relative_path, file_size_bytes, mtime_ms, locator_value "
                        "FROM media_item WHERE root_id = ?1 AND tombstone_at_ms IS NULL;");
        if (stmtRes.isOk() && stmtRes.value().bindInt64(1, rootId).isOk()) {
            while (true) {
                auto st = stmtRes.value().step();
                if (st.isErr() || !st.value())
                    break;
                ExistingRow row{
                    stmtRes.value().columnInt64(0), stmtRes.value().columnText(1),
                    stmtRes.value().columnInt64(2), stmtRes.value().columnInt64(3),
                    stmtRes.value().columnText(4),
                };
                byRelPath.emplace(row.relPath, std::move(row));
            }
        }
    }

    std::unordered_set<std::string> seenRelPaths;
    std::vector<RescanEntry> newCandidates;

    aurora::persistence::SqliteTransaction txn(db_);
    (void)txn.begin();

    for (const auto& entry : currentFiles) {
        if (entry.mtimeMs > 0 && nowMs > entry.mtimeMs &&
            (nowMs - entry.mtimeMs) < config.writeSettleWindowMs) {
            // File is still being written; defer until settled.
            ++stats.deferredWritingCount;
            seenRelPaths.insert(entry.relativePath);
            continue;
        }
        seenRelPaths.insert(entry.relativePath);

        if (auto it = byRelPath.find(entry.relativePath); it != byRelPath.end()) {
            const auto& ex = it->second;
            const bool sameSize = ex.sizeBytes == entry.sizeBytes;
            const bool sameMtime = ex.mtimeMs == entry.mtimeMs;
            const bool sameHash = entry.partialHash.empty() || ex.partialHash == entry.partialHash;
            if (sameSize && sameMtime && sameHash) {
                ++stats.unchangedCount;
                continue;
            }
            // Modified or replaced file at the same path -> update & re-probe if needed.
            auto upd = db_.prepare(
                "UPDATE media_item SET file_size_bytes = ?1, mtime_ms = ?2, locator_value = ?3, "
                "updated_at_ms = ?4 WHERE id = ?5;");
            if (upd.isOk()) {
                (void)upd.value().bindInt64(1, entry.sizeBytes);
                (void)upd.value().bindInt64(2, entry.mtimeMs);
                (void)upd.value().bindText(3, entry.partialHash);
                (void)upd.value().bindInt64(4, nowMs);
                (void)upd.value().bindInt64(5, ex.id);
                (void)upd.value().step();
                ++stats.updatedCount;
            }
        } else {
            newCandidates.push_back(entry);
        }
    }

    // Build lookup of missing (or cross-root tombstoned) rows by fingerprint for rename/move
    // reconciliation so watch_state and metadata survive.
    std::unordered_map<std::string, std::int64_t> missingByFingerprint;
    for (const auto& [rel, row] : byRelPath) {
        if (seenRelPaths.count(rel) == 0 && !row.partialHash.empty()) {
            missingByFingerprint.emplace(
                fingerprintKey(row.sizeBytes, row.mtimeMs, row.partialHash), row.id);
        }
    }
    // Also check recently tombstoned rows across any root (supports move across roots!).
    {
        auto tStmt =
            db_.prepare("SELECT id, file_size_bytes, mtime_ms, locator_value FROM media_item "
                        "WHERE tombstone_at_ms IS NOT NULL AND locator_value != '';");
        if (tStmt.isOk()) {
            while (true) {
                auto st = tStmt.value().step();
                if (st.isErr() || !st.value())
                    break;
                const std::string fp =
                    fingerprintKey(tStmt.value().columnInt64(1), tStmt.value().columnInt64(2),
                                   tStmt.value().columnText(3));
                missingByFingerprint.emplace(fp, tStmt.value().columnInt64(0));
            }
        }
    }

    std::unordered_set<std::int64_t> reconciledIds;
    SqliteMediaRepository mediaRepo(db_);
    for (const auto& cand : newCandidates) {
        const std::string fp = fingerprintKey(cand.sizeBytes, cand.mtimeMs, cand.partialHash);
        if (!cand.partialHash.empty()) {
            if (auto mIt = missingByFingerprint.find(fp); mIt != missingByFingerprint.end()) {
                const std::int64_t existingId = mIt->second;
                missingByFingerprint.erase(mIt);
                reconciledIds.insert(existingId);

                auto moveStmt = db_.prepare(
                    "UPDATE media_item SET root_id = ?1, relative_path = ?2, locator_hash = ?3, "
                    "tombstone_at_ms = NULL, updated_at_ms = ?4 WHERE id = ?5;");
                if (moveStmt.isOk()) {
                    (void)moveStmt.value().bindInt64(1, rootId);
                    (void)moveStmt.value().bindText(2, cand.relativePath);
                    (void)moveStmt.value().bindText(3,
                                                    computeLocatorHash(rootId, cand.relativePath));
                    (void)moveStmt.value().bindInt64(4, nowMs);
                    (void)moveStmt.value().bindInt64(5, existingId);
                    (void)moveStmt.value().step();
                    ++stats.renamedOrMovedCount;
                    continue;
                }
            }
        }

        const auto idRes = mediaRepo.upsert(MediaItemRecord{
            0,
            rootId,
            0,
            cand.partialHash,
            computeLocatorHash(rootId, cand.relativePath),
            cand.relativePath,
            cand.sizeBytes,
            cand.mtimeMs,
            CatalogMediaKind::Video,
            std::nullopt,
            nowMs,
            nowMs,
        });
        if (idRes.isOk()) {
            ++stats.addedCount;
            if (extractor_ != nullptr) {
                if (auto loc = domain::media::MediaLocator::fromLocalPath(cand.absoluteOrUri);
                    loc.isOk()) {
                    CatalogMetadataSync sync(*extractor_, mediaRepo);
                    (void)sync.extractAndStore(idRes.value(), loc.value(), nowMs);
                }
            }
        }
    }

    // Any remaining missing items in this root become tombstones.
    for (const auto& [rel, row] : byRelPath) {
        if (seenRelPaths.count(rel) == 0 && reconciledIds.count(row.id) == 0) {
            auto tomb = db_.prepare("UPDATE media_item SET tombstone_at_ms = ?1 WHERE id = ?2;");
            if (tomb.isOk()) {
                (void)tomb.value().bindInt64(1, nowMs);
                (void)tomb.value().bindInt64(2, row.id);
                (void)tomb.value().step();
                ++stats.tombstonedCount;
            }
        }
    }

    (void)txn.commit();
    stats.purgedCount = purgeExpiredTombstones(nowMs, config.tombstoneGracePeriodMs);
    return stats;
}

std::size_t IncrementalRescanner::purgeExpiredTombstones(std::int64_t nowMs,
                                                         std::int64_t gracePeriodMs) {
    const std::int64_t cutoff = nowMs - gracePeriodMs;
    auto stmtRes = db_.prepare(
        "DELETE FROM media_item WHERE tombstone_at_ms IS NOT NULL AND tombstone_at_ms <= ?1;");
    if (stmtRes.isErr() || stmtRes.value().bindInt64(1, cutoff).isErr()) {
        return 0;
    }
    if (stmtRes.value().step().isErr()) {
        return 0;
    }
    return static_cast<std::size_t>(db_.changes());
}

void IncrementalRescanner::onWatcherNotification(std::int64_t rootId, std::string_view relPath,
                                                 std::int64_t nowMs,
                                                 const RescanConfig& /*config*/) {
    if (!libraryActive_) {
        return;
    }
    for (auto& item : pendingNotifications_) {
        if (item.rootId == rootId && item.relPath == relPath) {
            item.lastEventMs = nowMs;
            return;
        }
    }
    pendingNotifications_.push_back(PendingNotification{rootId, std::string(relPath), nowMs});
}

std::vector<std::string> IncrementalRescanner::drainDebouncedPaths(std::int64_t rootId,
                                                                   std::int64_t nowMs,
                                                                   const RescanConfig& config) {
    std::vector<std::string> ready;
    auto it = pendingNotifications_.begin();
    while (it != pendingNotifications_.end()) {
        if (it->rootId == rootId && (nowMs - it->lastEventMs) >= config.debounceWindowMs) {
            ready.push_back(std::move(it->relPath));
            it = pendingNotifications_.erase(it);
        } else {
            ++it;
        }
    }
    return ready;
}

void IncrementalRescanner::setLibraryActive(bool active) {
    libraryActive_ = active;
    if (!active) {
        pendingNotifications_.clear();
        if (watcher_ != nullptr) {
            watcher_->stopAll();
        }
    }
}

} // namespace aurora::catalog
