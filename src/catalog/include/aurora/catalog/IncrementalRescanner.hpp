#pragma once

#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/catalog/CatalogScanner.hpp"
#include "aurora/catalog/LibraryRoots.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::catalog {

struct RescanEntry {
    std::string relativePath;
    std::string absoluteOrUri;
    std::int64_t sizeBytes{0};
    std::int64_t mtimeMs{0};
    std::string partialHash;
};

struct RescanStats {
    std::size_t unchangedCount{0};
    std::size_t addedCount{0};
    std::size_t updatedCount{0};
    std::size_t renamedOrMovedCount{0};
    std::size_t tombstonedCount{0};
    std::size_t purgedCount{0};
    std::size_t deferredWritingCount{0};
    bool skippedUnavailableRoot{false};
};

struct RescanConfig {
    std::int64_t tombstoneGracePeriodMs{7LL * 24 * 3600 * 1000};
    std::int64_t writeSettleWindowMs{2000};
    std::int64_t debounceWindowMs{500};
};

class IChangeWatcher {
  public:
    using ChangeCallback = std::function<void(std::int64_t rootId, std::string_view relPath)>;
    using OverflowCallback = std::function<void(std::int64_t rootId)>;

    virtual ~IChangeWatcher() = default;
    virtual bool start(std::int64_t rootId, std::string_view rootUri, ChangeCallback onChange,
                       OverflowCallback onOverflow) = 0;
    virtual void stop(std::int64_t rootId) = 0;
    virtual void stopAll() = 0;
};

class IncrementalRescanner {
  public:
    IncrementalRescanner(aurora::persistence::SqliteDatabase& db, IRootPathValidator& validator,
                         IChangeWatcher* watcher = nullptr,
                         IMetadataExtractor* extractor = nullptr);

    RescanStats rescanRoot(std::int64_t rootId, std::string_view rootUri,
                           const std::vector<RescanEntry>& currentFiles, std::int64_t nowMs,
                           const RescanConfig& config = {});

    std::size_t purgeExpiredTombstones(std::int64_t nowMs, std::int64_t gracePeriodMs);

    void onWatcherNotification(std::int64_t rootId, std::string_view relPath, std::int64_t nowMs,
                               const RescanConfig& config = {});
    [[nodiscard]] std::vector<std::string>
    drainDebouncedPaths(std::int64_t rootId, std::int64_t nowMs, const RescanConfig& config = {});

    void setLibraryActive(bool active);
    [[nodiscard]] bool isLibraryActive() const noexcept {
        return libraryActive_;
    }

  private:
    struct PendingNotification {
        std::int64_t rootId{0};
        std::string relPath;
        std::int64_t lastEventMs{0};
    };

    aurora::persistence::SqliteDatabase& db_;
    IRootPathValidator& validator_;
    IChangeWatcher* watcher_{nullptr};
    IMetadataExtractor* extractor_{nullptr};
    bool libraryActive_{true};
    std::vector<PendingNotification> pendingNotifications_;
};

} // namespace aurora::catalog
