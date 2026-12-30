#include "aurora/catalog/CatalogSchema.hpp"
#include "aurora/catalog/WatchHistoryService.hpp"
#include "aurora/persistence/MigrationRunner.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::catalog;
using namespace aurora::persistence;

namespace {

SqliteDatabase openMigratedMemoryDb() {
    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto db = std::move(dbRes.value());
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());
    return db;
}

std::int64_t insertSampleMedia(SqliteDatabase& db, std::int64_t rootId, const std::string& hash,
                               const std::string& title, std::int64_t durationMs) {
    SqliteMediaRepository repo(db);
    MediaItemRecord item;
    item.rootId = rootId;
    item.locatorKind = 0;
    item.locatorValue = "file:///media/" + hash + ".mp4";
    item.locatorHash = hash;
    item.relativePath = hash + ".mp4";
    item.mediaKind = CatalogMediaKind::Video;
    item.createdAtMs = 1000;
    item.updatedAtMs = 1000;
    auto idRes = repo.upsert(item);
    REQUIRE(idRes.isOk());

    MediaMetadataRecord meta;
    meta.mediaId = idRes.value();
    meta.title = title;
    meta.durationMs = durationMs;
    meta.extractedAtMs = 1000;
    REQUIRE(repo.upsertMetadata(meta).isOk());
    return idRes.value();
}

} // namespace

TEST_CASE("Slice 092: WatchHistoryService throttling, resume, auto-complete, and historyEnabled",
          "[catalog][watch_history]") {
    auto db = openMigratedMemoryDb();
    SqliteLibraryRootRepository rootRepo(db);
    LibraryRootRecord r1{0, 0, "file:///r1", "R1", true, 100, 100};
    LibraryRootRecord r2{0, 0, "file:///r2", "R2", true, 100, 100};
    const auto root1 = rootRepo.insert(r1).value();
    const auto root2 = rootRepo.insert(r2).value();

    const auto m1 = insertSampleMedia(db, root1, "h1", "Movie One", 100000);
    const auto m2 = insertSampleMedia(db, root2, "h2", "Movie Two", 100000);

    WatchHistoryConfig cfg;
    cfg.historyEnabled = false;
    cfg.persistThrottleMs = 5000;
    cfg.resumeMinPercent = 5.0;
    cfg.autoCompletePercent = 95.0;
    WatchHistoryService svc(db, cfg);

    // Disabled history writes nothing.
    REQUIRE(svc.recordProgress(m1, 20000, 100000, 1000, true).isOk());
    auto recentDisabled = svc.listRecentWatched(10);
    REQUIRE(recentDisabled.isOk());
    REQUIRE(recentDisabled.value().empty());

    // Enable history.
    svc.setHistoryEnabled(true);
    // First write happens immediately.
    REQUIRE(svc.recordProgress(m1, 3000, 100000, 1000, false).isOk());
    // Below 5% threshold -> not eligible for resume.
    auto evalLow = svc.evaluateResume(m1);
    REQUIRE(evalLow.isOk());
    REQUIRE_FALSE(evalLow.value().eligible);

    // Within throttle window (nowMs=3000, delta=2000 < 5000) -> buffered, DB still has 3000.
    REQUIRE(svc.recordProgress(m1, 25000, 100000, 3000, false).isOk());
    REQUIRE(svc.evaluateResume(m1).value().resumePositionMs == 0);

    // Flush on pause/stop persists buffered 25000 ms (25%).
    REQUIRE(svc.flushPending(3500).isOk());
    auto evalMid = svc.evaluateResume(m1);
    REQUIRE(evalMid.isOk());
    REQUIRE(evalMid.value().eligible);
    REQUIRE(evalMid.value().resumePositionMs == 25000);

    // >= 95% auto-completes and becomes ineligible for resume.
    REQUIRE(svc.recordProgress(m1, 96000, 100000, 9000, false).isOk());
    auto evalDone = svc.evaluateResume(m1);
    REQUIRE(evalDone.isOk());
    REQUIRE(evalDone.value().completed);
    REQUIRE_FALSE(evalDone.value().eligible);

    // Manual markUnwatched / markWatched.
    REQUIRE(svc.markUnwatched(m1).isOk());
    REQUIRE_FALSE(svc.evaluateResume(m1).value().completed);
    REQUIRE(svc.markWatched(m1, 100000, 10000).isOk());
    REQUIRE(svc.evaluateResume(m1).value().completed);

    // Granular clear per root.
    REQUIRE(svc.recordProgress(m2, 40000, 100000, 11000, true).isOk());
    REQUIRE(svc.listRecentWatched(10).value().size() == 2);
    REQUIRE(svc.clearRoot(root1).isOk());
    auto afterRootClear = svc.listRecentWatched(10).value();
    REQUIRE(afterRootClear.size() == 1);
    REQUIRE(afterRootClear[0].item.id == m2);

    // Clear item & listLibraryWithWatchState JOIN query.
    auto joined = svc.listLibraryWithWatchState(10, 0);
    REQUIRE(joined.isOk());
    REQUIRE(joined.value().size() == 2);
    REQUIRE(svc.clearItem(m2).isOk());
    REQUIRE(svc.listRecentWatched(10).value().empty());
}

TEST_CASE("Slice 092: WatchHistoryService migrates legacy RecentMediaEntry records",
          "[catalog][watch_history]") {
    auto db = openMigratedMemoryDb();
    WatchHistoryConfig cfg;
    cfg.historyEnabled = true;
    WatchHistoryService svc(db, cfg);

    std::vector<LegacyRecentEntry> legacy{
        {"file:///legacy/a.mkv", "legacy_hash_a", "Legacy Alpha", CatalogMediaKind::Video, 120000,
         30000, 500000},
        {"file:///legacy/b.mp3", "legacy_hash_b", "Legacy Beta", CatalogMediaKind::Audio, 60000,
         59000, 600000},
    };
    auto migRes = svc.migrateLegacyRecents(legacy);
    REQUIRE(migRes.isOk());
    REQUIRE(migRes.value() == 2);

    auto recent = svc.listRecentWatched(10).value();
    REQUIRE(recent.size() == 2);
    REQUIRE(recent[0].metadata.title == "Legacy Beta");
    REQUIRE(recent[0].watchState->completed);
    REQUIRE(recent[1].metadata.title == "Legacy Alpha");
    REQUIRE_FALSE(recent[1].watchState->completed);
    REQUIRE(recent[1].watchState->positionMs == 30000);
}
