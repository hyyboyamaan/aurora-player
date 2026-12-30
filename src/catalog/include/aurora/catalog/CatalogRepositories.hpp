#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::catalog {

enum class CatalogMediaKind : std::uint8_t {
    Unknown = 0,
    Video = 1,
    Audio = 2,
};

struct LibraryRootRecord {
    std::int64_t id{0};
    std::int32_t kind{0};
    std::string rootUri;
    std::string displayName;
    bool enabled{true};
    std::int64_t consentAcceptedAtMs{0};
    std::int64_t createdAtMs{0};
};

struct MediaItemRecord {
    std::int64_t id{0};
    std::optional<std::int64_t> rootId;
    std::int32_t locatorKind{0};
    std::string locatorValue;
    std::string locatorHash;
    std::string relativePath;
    std::int64_t fileSizeBytes{0};
    std::int64_t mtimeMs{0};
    CatalogMediaKind mediaKind{CatalogMediaKind::Unknown};
    std::optional<std::int64_t> tombstoneAtMs;
    std::int64_t createdAtMs{0};
    std::int64_t updatedAtMs{0};
};

struct MediaMetadataRecord {
    std::int64_t mediaId{0};
    std::string title;
    std::string artist;
    std::string album;
    std::int64_t durationMs{0};
    std::string videoCodec;
    std::string audioCodec;
    std::int32_t width{0};
    std::int32_t height{0};
    std::int32_t channels{0};
    std::string chaptersJson{"[]"};
    std::string tagsJson{"{}"};
    std::string extractionError;
    std::int64_t extractedAtMs{0};
};

struct WatchStateRecord {
    std::int64_t mediaId{0};
    std::int64_t positionMs{0};
    std::int64_t durationMs{0};
    std::int64_t playCount{0};
    bool completed{false};
    std::int64_t lastPlayedMs{0};
};

struct BookmarkRecord {
    std::int64_t id{0};
    std::int64_t mediaId{0};
    std::int64_t positionMs{0};
    std::string label;
    std::int64_t createdAtMs{0};
};

class ILibraryRootRepository {
  public:
    virtual ~ILibraryRootRepository() = default;
    [[nodiscard]] virtual domain::errors::Result<std::int64_t>
    insert(const LibraryRootRecord& root) = 0;
    [[nodiscard]] virtual domain::errors::Result<std::vector<LibraryRootRecord>>
    listAll() const = 0;
    virtual domain::errors::Result<void> removeById(std::int64_t rootId) = 0;
};

class IMediaRepository {
  public:
    virtual ~IMediaRepository() = default;
    [[nodiscard]] virtual domain::errors::Result<std::int64_t>
    upsert(const MediaItemRecord& item) = 0;
    [[nodiscard]] virtual domain::errors::Result<std::optional<MediaItemRecord>>
    findByLocatorHash(std::string_view locatorHash) const = 0;
    [[nodiscard]] virtual domain::errors::Result<std::vector<MediaItemRecord>>
    listByKindPaged(CatalogMediaKind kind, int limit, int offset) const = 0;
    virtual domain::errors::Result<void> upsertMetadata(const MediaMetadataRecord& meta) = 0;
    [[nodiscard]] virtual domain::errors::Result<std::optional<MediaMetadataRecord>>
    findMetadata(std::int64_t mediaId) const = 0;
};

class IWatchStateRepository {
  public:
    virtual ~IWatchStateRepository() = default;
    virtual domain::errors::Result<void> upsert(const WatchStateRecord& state) = 0;
    [[nodiscard]] virtual domain::errors::Result<std::optional<WatchStateRecord>>
    findByMediaId(std::int64_t mediaId) const = 0;
    [[nodiscard]] virtual domain::errors::Result<std::vector<WatchStateRecord>>
    listRecent(int limit) const = 0;
    virtual domain::errors::Result<void> clearAll() = 0;
};

class IBookmarkRepository {
  public:
    virtual ~IBookmarkRepository() = default;
    [[nodiscard]] virtual domain::errors::Result<std::int64_t>
    add(const BookmarkRecord& bookmark) = 0;
    [[nodiscard]] virtual domain::errors::Result<std::vector<BookmarkRecord>>
    listForMedia(std::int64_t mediaId) const = 0;
};

class SqliteLibraryRootRepository final : public ILibraryRootRepository {
  public:
    explicit SqliteLibraryRootRepository(aurora::persistence::SqliteDatabase& db) : db_(db) {}
    domain::errors::Result<std::int64_t> insert(const LibraryRootRecord& root) override;
    domain::errors::Result<std::vector<LibraryRootRecord>> listAll() const override;
    domain::errors::Result<void> removeById(std::int64_t rootId) override;

  private:
    aurora::persistence::SqliteDatabase& db_;
};

class SqliteMediaRepository final : public IMediaRepository {
  public:
    explicit SqliteMediaRepository(aurora::persistence::SqliteDatabase& db) : db_(db) {}
    domain::errors::Result<std::int64_t> upsert(const MediaItemRecord& item) override;
    domain::errors::Result<std::optional<MediaItemRecord>>
    findByLocatorHash(std::string_view locatorHash) const override;
    domain::errors::Result<std::vector<MediaItemRecord>>
    listByKindPaged(CatalogMediaKind kind, int limit, int offset) const override;
    domain::errors::Result<void> upsertMetadata(const MediaMetadataRecord& meta) override;
    domain::errors::Result<std::optional<MediaMetadataRecord>>
    findMetadata(std::int64_t mediaId) const override;

  private:
    aurora::persistence::SqliteDatabase& db_;
};

class SqliteWatchStateRepository final : public IWatchStateRepository {
  public:
    SqliteWatchStateRepository(aurora::persistence::SqliteDatabase& db, bool historyEnabled)
        : db_(db), historyEnabled_(historyEnabled) {}

    void setHistoryEnabled(bool enabled) noexcept {
        historyEnabled_ = enabled;
    }
    [[nodiscard]] bool historyEnabled() const noexcept {
        return historyEnabled_;
    }

    domain::errors::Result<void> upsert(const WatchStateRecord& state) override;
    domain::errors::Result<std::optional<WatchStateRecord>>
    findByMediaId(std::int64_t mediaId) const override;
    domain::errors::Result<std::vector<WatchStateRecord>> listRecent(int limit) const override;
    domain::errors::Result<void> clearAll() override;

  private:
    aurora::persistence::SqliteDatabase& db_;
    bool historyEnabled_{false};
};

class SqliteBookmarkRepository final : public IBookmarkRepository {
  public:
    explicit SqliteBookmarkRepository(aurora::persistence::SqliteDatabase& db) : db_(db) {}
    domain::errors::Result<std::int64_t> add(const BookmarkRecord& bookmark) override;
    domain::errors::Result<std::vector<BookmarkRecord>>
    listForMedia(std::int64_t mediaId) const override;

  private:
    aurora::persistence::SqliteDatabase& db_;
};

} // namespace aurora::catalog
