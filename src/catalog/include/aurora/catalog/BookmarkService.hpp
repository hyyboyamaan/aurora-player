#pragma once

#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/domain/errors/Result.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::catalog {

struct BookmarkItem {
    std::int64_t id{0};
    std::int64_t mediaId{0};
    std::int64_t positionMs{0};
    std::string label;
    std::string note;
    std::int64_t createdAtMs{0};
};

class BookmarkService {
  public:
    static constexpr std::size_t kMaxLabelBytes = 128;
    static constexpr std::size_t kMaxNoteBytes = 512;

    explicit BookmarkService(aurora::persistence::SqliteDatabase& db) : db_(db) {}

    [[nodiscard]] static std::string sanitizeUtf8Text(std::string_view input, std::size_t maxBytes);

    [[nodiscard]] domain::errors::Result<std::int64_t>
    addBookmark(std::int64_t mediaId, std::int64_t positionMs, std::string_view label,
                std::string_view note, std::int64_t nowMs);

    domain::errors::Result<void> renameBookmark(std::int64_t bookmarkId, std::string_view newLabel,
                                                std::string_view newNote);

    domain::errors::Result<void> deleteBookmark(std::int64_t bookmarkId);

    [[nodiscard]] domain::errors::Result<std::vector<BookmarkItem>>
    listForMedia(std::int64_t mediaId) const;

    [[nodiscard]] domain::errors::Result<std::vector<BookmarkItem>>
    listByLocatorOrHash(std::string_view locatorHash, std::string_view locatorValue) const;

  private:
    aurora::persistence::SqliteDatabase& db_;
};

} // namespace aurora::catalog
