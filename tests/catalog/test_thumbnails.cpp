#include "aurora/catalog/ThumbnailCache.hpp"

#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <vector>

using aurora::catalog::IThumbnailGenerator;
using aurora::catalog::ThumbnailCache;
using aurora::catalog::ThumbnailCacheConfig;
using aurora::catalog::ThumbnailVariant;
using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;

namespace {

class FakeThumbnailGenerator final : public IThumbnailGenerator {
  public:
    Result<std::vector<std::uint8_t>> generate(std::string_view /*locator*/,
                                               std::int64_t /*timestampMs*/,
                                               const ThumbnailVariant& /*variant*/) override {
        ++generateCalls;
        if (shouldFail) {
            return Result<std::vector<std::uint8_t>>::err(
                Error{ErrorCode::PlaybackDecoderError, "corrupt frame"});
        }
        return Result<std::vector<std::uint8_t>>::ok(std::vector<std::uint8_t>(payloadSize, 0x7E));
    }

    bool shouldFail{false};
    std::size_t payloadSize{64};
    int generateCalls{0};
};

} // namespace

TEST_CASE("Slice 091: LRU eviction, size limits, mtime invalidation, and clear",
          "[catalog][thumbnails]") {
    const auto dir = std::filesystem::temp_directory_path() / "aurora_thumb_test";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);

    FakeThumbnailGenerator gen;
    gen.payloadSize = 60;
    ThumbnailCacheConfig cfg;
    cfg.cacheDir = dir;
    cfg.maxCacheBytes = 100;
    ThumbnailCache cache(cfg, gen);

    std::atomic<bool> cancel{false};
    const auto r1 = cache.getOrGenerate("/a.mkv", "h1", 1000, 10000, {320, 180}, 1000, cancel);
    REQUIRE(r1.isOk());
    REQUIRE(std::filesystem::exists(r1.value()));
    REQUIRE(cache.currentBytes() == 60);

    // Second insert (60 + 60 > 100) evicts h1 via LRU.
    const auto r2 = cache.getOrGenerate("/b.mkv", "h2", 1000, 10000, {320, 180}, 2000, cancel);
    REQUIRE(r2.isOk());
    REQUIRE(cache.currentBytes() == 60);
    REQUIRE(cache.entryCount() == 1);
    REQUIRE_FALSE(std::filesystem::exists(r1.value()));

    // File mtime change invalidates and regenerates.
    const int beforeCalls = gen.generateCalls;
    const auto r2Updated =
        cache.getOrGenerate("/b.mkv", "h2", 2000, 10000, {320, 180}, 3000, cancel);
    REQUIRE(r2Updated.isOk());
    REQUIRE(gen.generateCalls == beforeCalls + 1);

    cache.clearAll();
    REQUIRE(cache.entryCount() == 0);
    REQUIRE(cache.currentBytes() == 0);
    REQUIRE_FALSE(std::filesystem::exists(r2Updated.value()));
    std::filesystem::remove_all(dir, ec);
}

TEST_CASE("Slice 091: disabled mode produces no files, cancellation, and negative cache",
          "[catalog][thumbnails]") {
    const auto dir = std::filesystem::temp_directory_path() / "aurora_thumb_disabled_test";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);

    FakeThumbnailGenerator gen;
    ThumbnailCacheConfig cfg;
    cfg.cacheDir = dir;
    cfg.thumbnailsEnabled = false;
    cfg.negativeCacheTtlMs = 5000;
    ThumbnailCache cache(cfg, gen);

    std::atomic<bool> cancel{false};
    REQUIRE(cache.getOrGenerate("/a.mkv", "h1", 1000, 10000, {320, 180}, 1000, cancel).isErr());
    REQUIRE_FALSE(std::filesystem::exists(dir));
    REQUIRE(gen.generateCalls == 0);

    // Enable, test cancellation.
    cache.setThumbnailsEnabled(true);
    cancel.store(true);
    REQUIRE(cache.getOrGenerate("/a.mkv", "h1", 1000, 10000, {320, 180}, 1000, cancel).isErr());
    REQUIRE(gen.generateCalls == 0);

    // Corrupt media negative-caches until TTL expires.
    cancel.store(false);
    gen.shouldFail = true;
    REQUIRE(cache.getOrGenerate("/bad.mkv", "bad", 1000, 10000, {320, 180}, 1000, cancel).isErr());
    REQUIRE(gen.generateCalls == 1);
    REQUIRE(cache.getOrGenerate("/bad.mkv", "bad", 1000, 10000, {320, 180}, 2000, cancel).isErr());
    REQUIRE(gen.generateCalls == 1);

    gen.shouldFail = false;
    REQUIRE(cache.getOrGenerate("/bad.mkv", "bad", 1000, 10000, {320, 180}, 7000, cancel).isOk());
    REQUIRE(gen.generateCalls == 2);

    std::filesystem::remove_all(dir, ec);
}
