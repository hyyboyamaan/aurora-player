#pragma once

#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/domain/errors/Result.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::catalog {

enum class WatchedFilter : std::uint8_t {
    Any = 0,
    Unwatched = 1,
    Watched = 2,
    InProgress = 3,
};

struct SearchFilter {
    std::string query;
    std::optional<CatalogMediaKind> mediaKind;
    std::optional<std::int64_t> rootId;
    std::optional<std::int64_t> minDurationMs;
    std::optional<std::int64_t> maxDurationMs;
    std::optional<std::int32_t> minWidth;
    std::optional<std::int32_t> minHeight;
    std::string videoCodec;
    std::string audioCodec;
    WatchedFilter watched{WatchedFilter::Any};
    std::optional<std::int64_t> addedAfterMs;
    std::optional<std::int64_t> addedBeforeMs;
    int limit{100};
    int offset{0};
};

struct HighlightSpan {
    std::size_t start{0};
    std::size_t length{0};

    bool operator==(const HighlightSpan&) const = default;
};

struct SearchResultItem {
    MediaItemRecord item;
    MediaMetadataRecord metadata;
    std::optional<WatchStateRecord> watchState;
    std::vector<HighlightSpan> titleHighlights;
    double rank{0.0};
};

class CatalogSearchEngine {
  public:
    explicit CatalogSearchEngine(aurora::persistence::SqliteDatabase& db) : db_(db) {}

    [[nodiscard]] static std::string sanitizeFtsQuery(std::string_view rawQuery);
    [[nodiscard]] static std::vector<std::string> extractSearchTokens(std::string_view rawQuery);
    [[nodiscard]] static std::vector<HighlightSpan>
    computeHighlightSpans(std::string_view text, const std::vector<std::string>& tokens);

    [[nodiscard]] domain::errors::Result<std::vector<SearchResultItem>>
    search(const SearchFilter& filter, const std::atomic<bool>* cancelFlag = nullptr) const;

  private:
    aurora::persistence::SqliteDatabase& db_;
};

} // namespace aurora::catalog
