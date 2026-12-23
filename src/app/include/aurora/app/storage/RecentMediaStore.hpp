#pragma once

#include "aurora/app/IRecentMediaStore.hpp"
#include "aurora/app/ISystemServices.hpp"
#include "aurora/app/storage/IFileSystem.hpp"
#include "aurora/domain/logging/ILogger.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace aurora::app::storage {

/// File-backed IRecentMediaStore with atomic temp-file writes, configurable cap,
/// locator deduplication, and instant privacy-aware wipe.
class JsonRecentMediaStore final : public IRecentMediaStore {
  public:
    static constexpr std::size_t kDefaultMaxEntries = 50;

    JsonRecentMediaStore(std::string storageDir, IFileSystem& fs, domain::logging::ILogger& logger,
                         std::size_t maxEntries = kDefaultMaxEntries, bool historyEnabled = true);

    void setHistoryEnabled(bool enabled);
    [[nodiscard]] bool historyEnabled() const noexcept {
        return historyEnabled_;
    }

    void setMaxEntries(std::size_t maxEntries);
    [[nodiscard]] std::size_t maxEntries() const noexcept {
        return maxEntries_;
    }

    domain::errors::Result<void> recordPlayed(const RecentMediaEntry& entry) override;
    [[nodiscard]] domain::errors::Result<std::vector<RecentMediaEntry>>
    listRecent(std::size_t limit) const override;
    domain::errors::Result<void> remove(const std::string& mediaId) override;
    domain::errors::Result<void> clear() override;

    /// Checks availability off the UI thread (returns true for non-LocalFile locators).
    [[nodiscard]] bool isEntryAvailable(const RecentMediaEntry& entry) const;

    /// Returns a safe label without raw full filesystem paths for logging/lists.
    [[nodiscard]] static std::string safeDisplayLabel(const RecentMediaEntry& entry);

  private:
    [[nodiscard]] std::string storePath() const;
    [[nodiscard]] std::string tempPath() const;
    void loadFromDisk();
    domain::errors::Result<void> flushToDisk() const;

    std::string storageDir_;
    IFileSystem& fs_;
    domain::logging::ILogger& logger_;
    std::size_t maxEntries_;
    bool historyEnabled_;
    std::vector<RecentMediaEntry> entries_{};
};

} // namespace aurora::app::storage
