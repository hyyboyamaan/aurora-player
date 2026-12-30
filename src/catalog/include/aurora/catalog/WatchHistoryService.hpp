#pragma once

#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/domain/errors/Result.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace aurora::catalog {

struct WatchHistoryConfig {
    double resumeMinPercent{5.0};
    double autoCompletePercent{95.0};
    std::int64_t persistThrottleMs{5000};
    bool historyEnabled{false};
};

struct ResumeEvaluation {
    bool eligible{false};
    std::int64_t resumePositionMs{0};
    bool completed{false};
};

struct LegacyRecentEntry {
    std::string locatorValue;
    std::string locatorHash;
    std::string title;
    CatalogMediaKind mediaKind{CatalogMediaKind::Unknown};
    std::int64_t durationMs{0};
    std::int64_t resumePositionMs{0};
    std::int64_t lastPlayedEpochMs{0};
};

struct LibraryWatchItem {
    MediaItemRecord item;
    MediaMetadataRecord metadata;
    std::optional<WatchStateRecord> watchState;
};

class WatchHistoryService {
  public:
    explicit WatchHistoryService(aurora::persistence::SqliteDatabase& db,
                                 WatchHistoryConfig config = {});

    void setHistoryEnabled(bool enabled) noexcept;
    [[nodiscard]] bool historyEnabled() const noexcept;

    void setConfig(const WatchHistoryConfig& config) noexcept;
    [[nodiscard]] const WatchHistoryConfig& config() const noexcept;

    [[nodiscard]] domain::errors::Result<ResumeEvaluation>
    evaluateResume(std::int64_t mediaId) const;

    domain::errors::Result<void> recordProgress(std::int64_t mediaId, std::int64_t positionMs,
                                                std::int64_t durationMs, std::int64_t nowMs,
                                                bool forceFlush = false);

    domain::errors::Result<void> flushPending(std::int64_t nowMs);

    domain::errors::Result<void> markWatched(std::int64_t mediaId, std::int64_t durationMs,
                                             std::int64_t nowMs);
    domain::errors::Result<void> markUnwatched(std::int64_t mediaId);

    [[nodiscard]] domain::errors::Result<int>
    migrateLegacyRecents(const std::vector<LegacyRecentEntry>& entries);

    domain::errors::Result<void> clearItem(std::int64_t mediaId);
    domain::errors::Result<void> clearRoot(std::int64_t rootId);
    domain::errors::Result<void> clearAll();

    [[nodiscard]] domain::errors::Result<std::vector<LibraryWatchItem>>
    listLibraryWithWatchState(int limit, int offset) const;

    [[nodiscard]] domain::errors::Result<std::vector<LibraryWatchItem>>
    listRecentWatched(int limit) const;

  private:
    struct PendingProgress {
        std::int64_t positionMs{0};
        std::int64_t durationMs{0};
        std::int64_t lastEventMs{0};
        bool completed{false};
    };

    domain::errors::Result<void> writeWatchState(std::int64_t mediaId, std::int64_t positionMs,
                                                 std::int64_t durationMs, bool completed,
                                                 std::int64_t nowMs, bool incrementPlayCount);

    aurora::persistence::SqliteDatabase& db_;
    WatchHistoryConfig config_;
    std::unordered_map<std::int64_t, PendingProgress> pending_;
    std::unordered_map<std::int64_t, std::int64_t> lastPersistedAtMs_;
};

} // namespace aurora::catalog
