#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace aurora::catalog {

struct ExportOptions {
    bool includeAbsolutePaths{false};
    std::int64_t exportedAtMs{0};
};

struct ImportLimits {
    std::size_t maxPayloadBytes{16u * 1024u * 1024u};
    std::size_t maxPlaylists{1000};
    std::size_t maxEntriesPerPlaylist{50000};
    std::size_t maxWatchHistory{100000};
    std::size_t maxBookmarks{50000};
    std::size_t maxSettingsKeys{1000};
};

struct ImportPreview {
    int schemaVersion{0};
    std::size_t playlistCount{0};
    std::size_t playlistEntryCount{0};
    std::size_t watchHistoryCount{0};
    std::size_t bookmarkCount{0};
    std::size_t settingsCount{0};
};

class DataPortabilityManager {
  public:
    static constexpr int kCurrentExportSchemaVersion = 1;

    explicit DataPortabilityManager(aurora::persistence::SqliteDatabase& db) : db_(db) {}

    [[nodiscard]] domain::errors::Result<std::string>
    exportUserData(const std::map<std::string, std::string>& settingsSnapshot,
                   const ExportOptions& options = {}) const;

    [[nodiscard]] domain::errors::Result<ImportPreview>
    previewImport(std::string_view jsonPayload, const ImportLimits& limits = {}) const;

    domain::errors::Result<ImportPreview>
    importUserData(std::string_view jsonPayload, std::map<std::string, std::string>& outSettings,
                   const ImportLimits& limits = {}, bool simulateFailureAfterWrite = false);

    domain::errors::Result<void>
    deleteAllLibraryData(const std::filesystem::path& thumbnailCacheDir);

    domain::errors::Result<void> resetApp(const std::filesystem::path& dbPath,
                                          const std::filesystem::path& thumbnailCacheDir,
                                          const std::filesystem::path& settingsFilePath,
                                          const std::filesystem::path& backupsDir);

    [[nodiscard]] static domain::errors::Result<std::size_t>
    pruneBackups(const std::filesystem::path& backupDir, std::size_t maxKeep);

  private:
    aurora::persistence::SqliteDatabase& db_;
};

} // namespace aurora::catalog
