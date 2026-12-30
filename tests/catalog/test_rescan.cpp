#include "aurora/catalog/CatalogSchema.hpp"
#include "aurora/catalog/IncrementalRescanner.hpp"
#include "aurora/persistence/MigrationRunner.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <catch2/catch_test_macros.hpp>
#include <set>
#include <string>
#include <vector>

using aurora::catalog::catalogSchemaMigrations;
using aurora::catalog::IChangeWatcher;
using aurora::catalog::IncrementalRescanner;
using aurora::catalog::IRootPathValidator;
using aurora::catalog::RescanConfig;
using aurora::catalog::RescanEntry;
using aurora::catalog::SqliteLibraryRootRepository;
using aurora::catalog::SqliteWatchStateRepository;
using aurora::catalog::WatchStateRecord;
using aurora::persistence::MigrationRunner;
using aurora::persistence::SqliteDatabase;

namespace {

class FakeValidator final : public IRootPathValidator {
  public:
    bool existsAndReadable(std::string_view uri) const override {
        return available.count(std::string(uri)) > 0;
    }
    bool isSystemDirectory(std::string_view) const override {
        return false;
    }
    std::string normalizeForComparison(std::string_view uri) const override {
        return std::string(uri);
    }
    std::set<std::string> available{"/rootA", "/rootB"};
};

class FakeWatcher final : public IChangeWatcher {
  public:
    bool start(std::int64_t, std::string_view, ChangeCallback, OverflowCallback) override {
        running = true;
        return true;
    }
    void stop(std::int64_t) override {}
    void stopAll() override {
        running = false;
        ++stopAllCalls;
    }
    bool running{true};
    int stopAllCalls{0};
};

} // namespace

TEST_CASE("Slice 089: unchanged skip, rename, cross-root move, modify, tombstone & purge",
          "[catalog][rescan]") {
    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto& db = dbRes.value();
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());

    SqliteLibraryRootRepository roots(db);
    const auto rootA = roots.insert({0, 0, "/rootA", "A", true, 1000, 1000}).value();
    const auto rootB = roots.insert({0, 0, "/rootB", "B", true, 1000, 1000}).value();

    FakeValidator validator;
    FakeWatcher watcher;
    IncrementalRescanner rescanner(db, validator, &watcher);
    RescanConfig cfg;
    cfg.tombstoneGracePeriodMs = 5000;
    cfg.writeSettleWindowMs = 1000;

    // Initial scan adds movie.mkv
    const auto s1 = rescanner.rescanRoot(
        rootA, "/rootA", {RescanEntry{"movie.mkv", "/rootA/movie.mkv", 2048, 1000, "fp-1"}}, 5000,
        cfg);
    REQUIRE(s1.addedCount == 1);

    // Attach watch state to movie.mkv
    SqliteWatchStateRepository watch(db, true);
    REQUIRE(watch.upsert(WatchStateRecord{1, 45000, 90000, 1, false, 6000}).isOk());

    // Rescan with unchanged file -> skipped
    const auto s2 = rescanner.rescanRoot(
        rootA, "/rootA", {RescanEntry{"movie.mkv", "/rootA/movie.mkv", 2048, 1000, "fp-1"}}, 7000,
        cfg);
    REQUIRE(s2.unchangedCount == 1);
    REQUIRE(s2.addedCount == 0);

    // Rename within rootA preserves id=1 and watch_state
    const auto s3 = rescanner.rescanRoot(
        rootA, "/rootA", {RescanEntry{"renamed.mkv", "/rootA/renamed.mkv", 2048, 1000, "fp-1"}},
        8000, cfg);
    REQUIRE(s3.renamedOrMovedCount == 1);
    REQUIRE(watch.findByMediaId(1).value()->positionMs == 45000);

    // Delete from rootA -> becomes tombstone, NOT purged yet; then move to rootB reconciles it!
    const auto s4 = rescanner.rescanRoot(rootA, "/rootA", {}, 9000, cfg);
    REQUIRE(s4.tombstonedCount == 1);
    REQUIRE(watch.findByMediaId(1).value().has_value());

    const auto s5 = rescanner.rescanRoot(
        rootB, "/rootB", {RescanEntry{"moved.mkv", "/rootB/moved.mkv", 2048, 1000, "fp-1"}}, 10000,
        cfg);
    REQUIRE(s5.renamedOrMovedCount == 1);
    REQUIRE(watch.findByMediaId(1).value()->positionMs == 45000);

    // Replace/modify file at moved.mkv -> updatedCount == 1
    const auto s6 = rescanner.rescanRoot(
        rootB, "/rootB", {RescanEntry{"moved.mkv", "/rootB/moved.mkv", 4096, 2000, "fp-new"}},
        11000, cfg);
    REQUIRE(s6.updatedCount == 1);

    // Delete from rootB and purge after grace period expires
    const auto s7 = rescanner.rescanRoot(rootB, "/rootB", {}, 12000, cfg);
    REQUIRE(s7.tombstonedCount == 1);
    REQUIRE(rescanner.purgeExpiredTombstones(18000, cfg.tombstoneGracePeriodMs) == 1);
}

TEST_CASE("Slice 089: debounce storm, still-writing file, unavailable drive, and watcher stop",
          "[catalog][rescan]") {
    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto& db = dbRes.value();
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());

    SqliteLibraryRootRepository roots(db);
    const auto rootA = roots.insert({0, 0, "/rootA", "A", true, 1000, 1000}).value();

    FakeValidator validator;
    FakeWatcher watcher;
    IncrementalRescanner rescanner(db, validator, &watcher);
    RescanConfig cfg;
    cfg.writeSettleWindowMs = 2000;
    cfg.debounceWindowMs = 500;

    // Still-writing file (nowMs - mtimeMs < 2000) is deferred
    const auto s1 = rescanner.rescanRoot(
        rootA, "/rootA", {RescanEntry{"copying.mkv", "/rootA/copying.mkv", 100, 9500, "fp"}}, 10000,
        cfg);
    REQUIRE(s1.deferredWritingCount == 1);
    REQUIRE(s1.addedCount == 0);

    // Unavailable removable drive is skipped safely
    validator.available.erase("/rootA");
    const auto s2 = rescanner.rescanRoot(rootA, "/rootA", {}, 12000, cfg);
    REQUIRE(s2.skippedUnavailableRoot);

    // Notification storm debounces duplicate events for the same path
    rescanner.onWatcherNotification(rootA, "a.mkv", 1000, cfg);
    rescanner.onWatcherNotification(rootA, "a.mkv", 1100, cfg);
    rescanner.onWatcherNotification(rootA, "a.mkv", 1200, cfg);
    REQUIRE(rescanner.drainDebouncedPaths(rootA, 1400, cfg).empty());
    const auto ready = rescanner.drainDebouncedPaths(rootA, 1750, cfg);
    REQUIRE(ready.size() == 1);

    // Disabling library stops watchers immediately
    rescanner.setLibraryActive(false);
    REQUIRE_FALSE(watcher.running);
    REQUIRE(watcher.stopAllCalls == 1);
}
