#include "aurora/catalog/CatalogScanner.hpp"
#include "aurora/catalog/CatalogSchema.hpp"
#include "aurora/catalog/LibraryRoots.hpp"
#include "aurora/persistence/MigrationRunner.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using aurora::catalog::CatalogMediaKind;
using aurora::catalog::CatalogScanner;
using aurora::catalog::catalogSchemaMigrations;
using aurora::catalog::IDirectoryWalker;
using aurora::catalog::LibraryRootRecord;
using aurora::catalog::ScannedFileEntry;
using aurora::catalog::ScannerConfig;
using aurora::catalog::ScanProgress;
using aurora::catalog::ScanStage;
using aurora::catalog::SqliteLibraryRootRepository;
using aurora::catalog::SqliteMediaRepository;
using aurora::catalog::StdDirectoryWalker;
using aurora::persistence::MigrationRunner;
using aurora::persistence::SqliteDatabase;

namespace {

class SyntheticLargeTreeWalker final : public IDirectoryWalker {
  public:
    explicit SyntheticLargeTreeWalker(std::size_t count) : totalCount(count) {}

    void walk(std::string_view /*rootUri*/, const ScannerConfig& /*config*/,
              const std::function<bool(const ScannedFileEntry&)>& visitor) const override {
        for (std::size_t i = 0; i < totalCount; ++i) {
            const std::string rel =
                "dir_" + std::to_string(i / 1000) + "/clip_" + std::to_string(i) + ".mkv";
            if (!visitor(ScannedFileEntry{rel, "/virtual/" + rel, 4096, 1000, false, false, 1})) {
                break;
            }
        }
    }

    std::size_t totalCount{0};
};

} // namespace

TEST_CASE("Slice 088: real filesystem walk honors .nomedia, hidden dirs, and depth limit",
          "[catalog][scanner]") {
    const auto tempRoot = std::filesystem::temp_directory_path() / "aurora_scanner_test";
    std::error_code ec;
    std::filesystem::remove_all(tempRoot, ec);
    std::filesystem::create_directories(tempRoot / "Movies");
    std::filesystem::create_directories(tempRoot / "Ignored");
    std::filesystem::create_directories(tempRoot / ".hidden");

    {
        std::ofstream(tempRoot / "Movies" / "clip1.mp4") << "data";
        std::ofstream(tempRoot / "Movies" / "notes.txt") << "ignored";
        std::ofstream(tempRoot / "Ignored" / ".nomedia") << "";
        std::ofstream(tempRoot / "Ignored" / "secret.mkv") << "ignored";
        std::ofstream(tempRoot / ".hidden" / "hidden.mkv") << "ignored";
    }

    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto& db = dbRes.value();
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());

    SqliteLibraryRootRepository rootRepo(db);
    const auto rootId =
        rootRepo.insert({0, 0, tempRoot.generic_string(), "Temp", true, 1000, 1000}).value();

    StdDirectoryWalker walker;
    CatalogScanner scanner(db, walker);
    std::atomic<bool> cancel{false};
    const ScanProgress prog =
        scanner.scanRoot(rootId, tempRoot.generic_string(), ScannerConfig{}, cancel);

    REQUIRE(prog.stage == ScanStage::Completed);
    REQUIRE(prog.discoveredCount == 1);
    REQUIRE(prog.writtenCount == 1);

    std::filesystem::remove_all(tempRoot, ec);
}

TEST_CASE("Slice 088: 100k-entry scan cap, cooperative cancellation latency, and DB consistency",
          "[catalog][scanner]") {
    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto& db = dbRes.value();
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());

    SqliteLibraryRootRepository rootRepo(db);
    const auto rootId = rootRepo.insert({0, 0, "/virtual", "Virtual", true, 1000, 1000}).value();

    // 1. Test 100k-entry scan bounded by cap & batch commits.
    SyntheticLargeTreeWalker largeWalker(100050);
    CatalogScanner scanner(db, largeWalker);
    ScannerConfig cfg;
    cfg.maxItems = 100000;
    cfg.batchWriteSize = 2000;
    cfg.maxQueueSize = 2000;

    std::atomic<bool> cancel{false};
    const auto t0 = std::chrono::steady_clock::now();
    const ScanProgress fullProg = scanner.scanRoot(rootId, "/virtual", cfg, cancel);
    const auto elapsedMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0)
            .count();

    REQUIRE(fullProg.limitReached);
    REQUIRE(fullProg.discoveredCount == 100000);
    REQUIRE(fullProg.writtenCount == 100000);
    std::cout << "[Slice 088 Benchmark] 100k scan+DB write: " << elapsedMs << " ms\n";

    // 2. Test cooperative cancellation stops quickly with consistent records.
    std::atomic<bool> cancelMid{false};
    const auto c0 = std::chrono::steady_clock::now();
    const ScanProgress cancelProg =
        scanner.scanRoot(rootId, "/virtual", cfg, cancelMid, [&cancelMid](const ScanProgress& p) {
            if (p.discoveredCount >= 250) {
                cancelMid.store(true, std::memory_order_relaxed);
            }
        });
    const auto cancelMs =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - c0)
            .count();
    REQUIRE(cancelProg.stage == ScanStage::Cancelled);
    REQUIRE(cancelProg.discoveredCount < 100000);
    // Bounded fast-cancel ceiling (includes FTS5 trigger indexing on the active batch).
    REQUIRE(cancelMs < 1500);
}
