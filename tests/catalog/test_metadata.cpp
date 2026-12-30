#include "aurora/catalog/CatalogSchema.hpp"
#include "aurora/catalog/MetadataExtractor.hpp"
#include "aurora/persistence/MigrationRunner.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <string>
#include <thread>

using aurora::catalog::CatalogMediaKind;
using aurora::catalog::CatalogMetadataSync;
using aurora::catalog::catalogSchemaMigrations;
using aurora::catalog::IMetadataProbeBackend;
using aurora::catalog::MediaItemRecord;
using aurora::catalog::MetadataExtractLimits;
using aurora::catalog::RawProbeOutput;
using aurora::catalog::SafeMetadataExtractor;
using aurora::catalog::SqliteMediaRepository;
using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;
using aurora::domain::media::MediaLocator;
using aurora::persistence::MigrationRunner;
using aurora::persistence::SqliteDatabase;

namespace {

class FakeProbeBackend final : public IMetadataProbeBackend {
  public:
    Result<RawProbeOutput> probe(const MediaLocator& /*locator*/,
                                 std::size_t maxCoverArtBytes) override {
        ++probeCalls;
        if (delayMs.count() > 0) {
            std::this_thread::sleep_for(delayMs);
        }
        if (failWithCode.has_value()) {
            return Result<RawProbeOutput>::err(Error{*failWithCode, "probe failed"});
        }
        RawProbeOutput out = nextOutput;
        if (out.coverArtBytes.size() > maxCoverArtBytes) {
            out.coverArtOversized = true;
            out.coverArtBytes.clear();
        }
        return Result<RawProbeOutput>::ok(std::move(out));
    }

    RawProbeOutput nextOutput;
    std::optional<ErrorCode> failWithCode;
    std::chrono::milliseconds delayMs{0};
    int probeCalls{0};
};

} // namespace

TEST_CASE("Slice 086: normalizes Unicode, strips control chars, caps tags and cover art",
          "[catalog][metadata]") {
    FakeProbeBackend backend;
    backend.nextOutput.title = std::string("Film\x01\x02 Title \xFF\xFE 日本語");
    backend.nextOutput.artist = "Artist";
    backend.nextOutput.durationMs = 123456;
    backend.nextOutput.videoCodec = "av1";
    backend.nextOutput.audioCodec = "opus";
    backend.nextOutput.width = 1920;
    backend.nextOutput.height = 1080;
    backend.nextOutput.channels = 2;
    for (int i = 0; i < 100; ++i) {
        backend.nextOutput.tags.emplace_back("k_" + std::to_string(i), std::string(1000, 'z'));
    }
    backend.nextOutput.coverArtBytes.assign(1024 * 1024, 0xAB);

    SafeMetadataExtractor extractor(backend);
    MetadataExtractLimits limits;
    limits.maxTagCount = 16;
    limits.maxTagValueBytes = 64;
    limits.maxCoverArtBytes = 512 * 1024;

    const auto res = extractor.extract(MediaLocator::fromLocalPath("/media/a.mkv").value(), limits);
    REQUIRE(res.isOk());
    const auto& norm = res.value();
    REQUIRE(norm.title.find('\x01') == std::string::npos);
    REQUIRE(norm.title.find("日本語") != std::string::npos);
    REQUIRE(norm.tags.size() == 16);
    REQUIRE(norm.tags.at("k_0").size() == 64);
    REQUIRE(norm.coverArtTruncated);
    REQUIRE(norm.coverArtBytes.empty());
}

TEST_CASE("Slice 086: enforces probe timeout and records typed error without re-probing",
          "[catalog][metadata]") {
    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto& db = dbRes.value();
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());

    SqliteMediaRepository media(db);
    const auto mediaId =
        media.upsert(MediaItemRecord{0, std::nullopt, 0, "/bad.mkv", "bad-hash", "bad.mkv", 100,
                                     100, CatalogMediaKind::Video, std::nullopt, 100, 100});
    REQUIRE(mediaId.isOk());

    FakeProbeBackend backend;
    backend.delayMs = std::chrono::milliseconds(150);

    SafeMetadataExtractor extractor(backend);
    CatalogMetadataSync sync(extractor, media);

    MetadataExtractLimits limits;
    limits.timeout = std::chrono::milliseconds(30);

    REQUIRE(sync.extractAndStore(mediaId.value(), MediaLocator::fromLocalPath("/bad.mkv").value(),
                                 1000, limits)
                .isOk());
    const auto stored = media.findMetadata(mediaId.value()).value();
    REQUIRE(stored.has_value());
    REQUIRE_FALSE(stored->extractionError.empty());
    REQUIRE(backend.probeCalls == 1);

    // Second call skips re-probing because an extraction error is already recorded.
    REQUIRE(sync.extractAndStore(mediaId.value(), MediaLocator::fromLocalPath("/bad.mkv").value(),
                                 2000, limits)
                .isOk());
    REQUIRE(backend.probeCalls == 1);
}
