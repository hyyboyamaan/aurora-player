#include "aurora/catalog/ThumbnailCache.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <system_error>

namespace aurora::catalog {
namespace {

using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;

} // namespace

ThumbnailCache::ThumbnailCache(ThumbnailCacheConfig config, IThumbnailGenerator& generator)
    : config_(std::move(config)), generator_(generator) {}

std::string ThumbnailCache::computeKey(std::string_view locatorHash, std::int64_t mtimeMs,
                                       const ThumbnailVariant& variant) {
    std::uint64_t h = 14695981039346656037ULL;
    const std::string raw = std::string(locatorHash) + "|" + std::to_string(mtimeMs) + "|" +
                            std::to_string(variant.widthPx) + "x" +
                            std::to_string(variant.heightPx);
    for (const char c : raw) {
        h ^= static_cast<unsigned char>(c);
        h *= 1099511628211ULL;
    }
    std::ostringstream out;
    out << std::hex << std::setw(16) << std::setfill('0') << h << '_' << std::dec << variant.widthPx
        << 'x' << variant.heightPx;
    return out.str();
}

std::int64_t ThumbnailCache::heuristicTimestampMs(std::int64_t durationMs) noexcept {
    if (durationMs <= 0) {
        return 0;
    }
    const std::int64_t target = (durationMs * 15) / 100;
    return std::clamp<std::int64_t>(target, (std::min<std::int64_t>)(1000, durationMs), 60000);
}

void ThumbnailCache::touchLru(const std::string& key) {
    if (auto it = entries_.find(key); it != entries_.end()) {
        lruList_.splice(lruList_.begin(), lruList_, it->second);
    }
}

void ThumbnailCache::evictIfNeeded() {
    while (currentBytes_ > config_.maxCacheBytes && !lruList_.empty()) {
        const CacheEntry victim = lruList_.back();
        lruList_.pop_back();
        entries_.erase(victim.key);
        currentBytes_ -= victim.sizeBytes;
        std::error_code ec;
        std::filesystem::remove(victim.filePath, ec);
    }
}

Result<std::filesystem::path>
ThumbnailCache::getOrGenerate(std::string_view locator, std::string_view locatorHash,
                              std::int64_t mtimeMs, std::int64_t durationMs,
                              const ThumbnailVariant& variant, std::int64_t nowMs,
                              const std::atomic<bool>& cancelFlag) {
    if (!isActive()) {
        return Result<std::filesystem::path>::err(
            Error{ErrorCode::PlatformUnavailable, "Thumbnail generation is disabled or paused"});
    }
    if (cancelFlag.load(std::memory_order_relaxed)) {
        return Result<std::filesystem::path>::err(
            Error{ErrorCode::PlatformDialogCancelled, "Thumbnail generation cancelled"});
    }

    const std::string key = computeKey(locatorHash, mtimeMs, variant);
    if (auto it = entries_.find(key); it != entries_.end()) {
        touchLru(key);
        return Result<std::filesystem::path>::ok(it->second->filePath);
    }

    if (auto negIt = negativeExpiryMs_.find(key); negIt != negativeExpiryMs_.end()) {
        if (nowMs < negIt->second) {
            return Result<std::filesystem::path>::err(
                Error{ErrorCode::FileReadFailed, "Cached negative thumbnail result"});
        }
        negativeExpiryMs_.erase(negIt);
    }

    auto genRes = generator_.generate(locator, heuristicTimestampMs(durationMs), variant);
    if (cancelFlag.load(std::memory_order_relaxed)) {
        return Result<std::filesystem::path>::err(
            Error{ErrorCode::PlatformDialogCancelled, "Thumbnail generation cancelled"});
    }
    if (genRes.isErr() || genRes.value().empty() ||
        genRes.value().size() > config_.maxSingleEntryBytes) {
        negativeExpiryMs_[key] = nowMs + config_.negativeCacheTtlMs;
        return Result<std::filesystem::path>::err(
            genRes.isErr() ? genRes.error()
                           : Error{ErrorCode::FileUnsupportedFormat, "Invalid thumbnail payload"});
    }

    if (genRes.value().size() > config_.maxCacheBytes) {
        return Result<std::filesystem::path>::err(
            Error{ErrorCode::FileWriteFailed, "Thumbnail exceeds max cache budget"});
    }

    std::error_code ec;
    std::filesystem::create_directories(config_.cacheDir, ec);
    const std::filesystem::path destPath = config_.cacheDir / (key + ".thumb");
    {
        std::ofstream out(destPath, std::ios::binary | std::ios::trunc);
        if (!out) {
            return Result<std::filesystem::path>::err(
                Error{ErrorCode::FileWriteFailed, "Failed to write thumbnail cache file"});
        }
        out.write(reinterpret_cast<const char*>(genRes.value().data()),
                  static_cast<std::streamsize>(genRes.value().size()));
    }

    const std::size_t sz = genRes.value().size();
    lruList_.push_front(CacheEntry{key, destPath, sz});
    entries_[key] = lruList_.begin();
    currentBytes_ += sz;
    evictIfNeeded();
    return Result<std::filesystem::path>::ok(destPath);
}

void ThumbnailCache::setThumbnailsEnabled(bool enabled) {
    config_.thumbnailsEnabled = enabled;
}

void ThumbnailCache::setLibraryEnabled(bool enabled) {
    config_.libraryEnabled = enabled;
}

void ThumbnailCache::clearAll() {
    std::error_code ec;
    for (const auto& entry : lruList_) {
        std::filesystem::remove(entry.filePath, ec);
    }
    lruList_.clear();
    entries_.clear();
    negativeExpiryMs_.clear();
    currentBytes_ = 0;
}

} // namespace aurora::catalog
