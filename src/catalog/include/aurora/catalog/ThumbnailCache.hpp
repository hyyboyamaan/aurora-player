#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <list>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace aurora::catalog {

struct ThumbnailVariant {
    std::uint32_t widthPx{320};
    std::uint32_t heightPx{180};
};

struct ThumbnailCacheConfig {
    static constexpr std::size_t kDefaultMaxCacheBytes = 128ULL * 1024ULL * 1024ULL;

    std::filesystem::path cacheDir;
    std::size_t maxCacheBytes{kDefaultMaxCacheBytes};
    std::size_t maxSingleEntryBytes{4ULL * 1024ULL * 1024ULL};
    std::int64_t negativeCacheTtlMs{24LL * 3600 * 1000};
    bool libraryEnabled{true};
    bool thumbnailsEnabled{true};
};

class IThumbnailGenerator {
  public:
    virtual ~IThumbnailGenerator() = default;
    [[nodiscard]] virtual domain::errors::Result<std::vector<std::uint8_t>>
    generate(std::string_view locator, std::int64_t timestampMs,
             const ThumbnailVariant& variant) = 0;
};

class ThumbnailCache {
  public:
    ThumbnailCache(ThumbnailCacheConfig config, IThumbnailGenerator& generator);

    [[nodiscard]] static std::string computeKey(std::string_view locatorHash, std::int64_t mtimeMs,
                                                const ThumbnailVariant& variant);

    /// Heuristic timestamp (e.g. 15% of duration, clamped to [1s, 60s]).
    [[nodiscard]] static std::int64_t heuristicTimestampMs(std::int64_t durationMs) noexcept;

    [[nodiscard]] domain::errors::Result<std::filesystem::path>
    getOrGenerate(std::string_view locator, std::string_view locatorHash, std::int64_t mtimeMs,
                  std::int64_t durationMs, const ThumbnailVariant& variant, std::int64_t nowMs,
                  const std::atomic<bool>& cancelFlag);

    void setThumbnailsEnabled(bool enabled);
    void setLibraryEnabled(bool enabled);
    void setPausedForPower(bool paused) noexcept {
        pausedForPower_ = paused;
    }
    void clearAll();

    [[nodiscard]] std::size_t currentBytes() const noexcept {
        return currentBytes_;
    }
    [[nodiscard]] std::size_t entryCount() const noexcept {
        return entries_.size();
    }
    [[nodiscard]] bool isActive() const noexcept {
        return config_.libraryEnabled && config_.thumbnailsEnabled && !pausedForPower_;
    }

  private:
    struct CacheEntry {
        std::string key;
        std::filesystem::path filePath;
        std::size_t sizeBytes{0};
    };

    void touchLru(const std::string& key);
    void evictIfNeeded();

    ThumbnailCacheConfig config_;
    IThumbnailGenerator& generator_;
    bool pausedForPower_{false};
    std::size_t currentBytes_{0};
    std::list<CacheEntry> lruList_;
    std::unordered_map<std::string, std::list<CacheEntry>::iterator> entries_;
    std::unordered_map<std::string, std::int64_t> negativeExpiryMs_;
};

} // namespace aurora::catalog
