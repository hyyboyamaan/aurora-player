#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::catalog {

struct CatalogPlaylistSummary {
    std::int64_t id{0};
    std::string name;
    std::int64_t entryCount{0};
    std::int64_t createdAtMs{0};
    std::int64_t updatedAtMs{0};
};

struct CatalogPlaylistEntry {
    std::int64_t entryId{0};
    std::int64_t playlistId{0};
    std::int64_t mediaId{0};
    std::int64_t positionIndex{0};
    std::string locatorValue;
    std::string title;
    std::int64_t durationMs{0};
    bool isAvailable{true};
};

struct SmartPlaylistRecord {
    std::int64_t id{0};
    std::string name;
    std::string filterJson;
    std::int64_t createdAtMs{0};
    std::int64_t updatedAtMs{0};
};

struct SavedQueueEntry {
    std::optional<std::int64_t> mediaId;
    std::string locatorValue;
    std::string locatorHash;
    std::string title;
    bool isAvailable{true};
};

struct SavedQueueState {
    std::int64_t activeIndex{0};
    std::int64_t positionMs{0};
    std::int64_t updatedAtMs{0};
    std::vector<SavedQueueEntry> entries;
};

class SqlitePlaylistStore {
  public:
    static constexpr std::int64_t kOrderGap = 1024;

    explicit SqlitePlaylistStore(aurora::persistence::SqliteDatabase& db) : db_(db) {}

    [[nodiscard]] domain::errors::Result<std::int64_t> createPlaylist(std::string_view name,
                                                                      std::int64_t nowMs);
    domain::errors::Result<void> renamePlaylist(std::int64_t playlistId, std::string_view newName,
                                                std::int64_t nowMs);
    domain::errors::Result<void> deletePlaylist(std::int64_t playlistId);
    [[nodiscard]] domain::errors::Result<std::vector<CatalogPlaylistSummary>> listPlaylists() const;

    [[nodiscard]] domain::errors::Result<std::int64_t> addEntry(std::int64_t playlistId,
                                                                std::int64_t mediaId);
    domain::errors::Result<void> addEntriesBatch(std::int64_t playlistId,
                                                 const std::vector<std::int64_t>& mediaIds);
    domain::errors::Result<void> removeEntry(std::int64_t entryId);
    domain::errors::Result<void> moveEntry(std::int64_t playlistId, std::int64_t entryId,
                                           std::size_t targetIndex);
    [[nodiscard]] domain::errors::Result<std::vector<CatalogPlaylistEntry>>
    listEntries(std::int64_t playlistId) const;

    [[nodiscard]] domain::errors::Result<std::int64_t>
    createSmartPlaylist(std::string_view name, std::string_view filterJson, std::int64_t nowMs);
    [[nodiscard]] domain::errors::Result<std::vector<SmartPlaylistRecord>>
    listSmartPlaylists() const;
    domain::errors::Result<void> deleteSmartPlaylist(std::int64_t smartPlaylistId);

    domain::errors::Result<void> saveQueueState(const SavedQueueState& state);
    [[nodiscard]] domain::errors::Result<SavedQueueState> restoreQueueState() const;

    [[nodiscard]] domain::errors::Result<std::string>
    exportPlaylistToM3u(std::int64_t playlistId) const;
    [[nodiscard]] domain::errors::Result<int>
    importM3uIntoPlaylist(std::int64_t playlistId, std::string_view m3uContent, std::int64_t nowMs);

  private:
    domain::errors::Result<void> compactOrderLocked(std::int64_t playlistId);

    aurora::persistence::SqliteDatabase& db_;
};

} // namespace aurora::catalog
