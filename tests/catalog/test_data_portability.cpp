#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/catalog/CatalogSchema.hpp"
#include "aurora/catalog/DataPortability.hpp"
#include "aurora/catalog/SqlitePlaylistStore.hpp"
#include "aurora/persistence/MigrationRunner.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <thread>

using namespace aurora::catalog;
using namespace aurora::persistence;

namespace {

struct TempDirGuard {
    std::filesystem::path dir;
    explicit TempDirGuard(const std::string& name) {
        dir = std::filesystem::temp_directory_path() / name;
        std::filesystem::remove_all(dir);
        std::filesystem::create_directories(dir);
    }
    ~TempDirGuard() {
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);
    }
};

SqliteDatabase openMigratedMemoryDb() {
    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto db = std::move(dbRes.value());
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());
    return db;
}

} // namespace

TEST_CASE("Slice 095: Export redacts absolute paths by default and import roundtrips",
          "[catalog][data_portability]") {
    auto srcDb = openMigratedMemoryDb();
    SqliteMediaRepository mediaRepo(srcDb);
    MediaItemRecord m;
    m.locatorValue = "C:/Users/SecretUser/Movies/SecretFilm.mkv";
    m.locatorHash = "hash_secret_1";
    m.relativePath = "Movies/SecretFilm.mkv";
    m.mediaKind = CatalogMediaKind::Video;
    const auto mid = mediaRepo.upsert(m).value();

    SqlitePlaylistStore srcPlaylists(srcDb);
    const auto pid = srcPlaylists.createPlaylist("Night Watch", 1000).value();
    REQUIRE(srcPlaylists.addEntry(pid, mid).isOk());

    SqliteWatchStateRepository srcWatch(srcDb, true);
    REQUIRE(srcWatch.upsert(WatchStateRecord{mid, 45000, 120000, 1, false, 2000}).isOk());

    SqliteBookmarkRepository srcBm(srcDb);
    REQUIRE(srcBm.add(BookmarkRecord{0, mid, 12000, "Scene 1", 3000}).isOk());

    DataPortabilityManager exporter(srcDb);
    std::map<std::string, std::string> settings{{"playback.volume", "85"}, {"ui.theme", "dark"}};
    auto redactedJson = exporter.exportUserData(settings, ExportOptions{false, 9999});
    REQUIRE(redactedJson.isOk());
    REQUIRE(redactedJson.value().find("SecretUser") == std::string::npos);

    auto fullJson = exporter.exportUserData(settings, ExportOptions{true, 9999});
    REQUIRE(fullJson.isOk());
    REQUIRE(fullJson.value().find("SecretUser") != std::string::npos);

    // Dry-run preview + import into a fresh DB.
    auto dstDb = openMigratedMemoryDb();
    DataPortabilityManager importer(dstDb);
    auto preview = importer.previewImport(redactedJson.value());
    REQUIRE(preview.isOk());
    REQUIRE(preview.value().playlistCount == 1);
    REQUIRE(preview.value().playlistEntryCount == 1);
    REQUIRE(preview.value().watchHistoryCount == 1);
    REQUIRE(preview.value().bookmarkCount == 1);
    REQUIRE(preview.value().settingsCount == 2);

    std::map<std::string, std::string> dstSettings;
    auto impRes = importer.importUserData(redactedJson.value(), dstSettings);
    REQUIRE(impRes.isOk());
    REQUIRE(dstSettings["playback.volume"] == "85");
    SqlitePlaylistStore dstPlaylists(dstDb);
    REQUIRE(dstPlaylists.listPlaylists().value().size() == 1);
}

TEST_CASE("Slice 095: Hostile import payloads and transactional rollback",
          "[catalog][data_portability]") {
    auto db = openMigratedMemoryDb();
    DataPortabilityManager mgr(db);
    std::map<std::string, std::string> settings;

    // Path traversal rejected.
    const std::string traversalJson = R"({
      "schema_version": 1,
      "playlists": [{"name": "Evil", "entries": [{"relative_path": "../../etc/passwd"}]}]
    })";
    REQUIRE(mgr.previewImport(traversalJson).isErr());
    REQUIRE(mgr.importUserData(traversalJson, settings).isErr());

    // Payload size limit enforced.
    ImportLimits tinyLimits;
    tinyLimits.maxPayloadBytes = 32;
    REQUIRE(mgr.previewImport(traversalJson, tinyLimits).isErr());

    // Simulated failure rolls back partial writes.
    const std::string validJson = R"({
      "schema_version": 1,
      "playlists": [{"name": "RollbackTest", "entries": [{"locator_hash": "h1", "relative_path": "a.mp4"}]}],
      "settings": {"k": "v"}
    })";
    REQUIRE(mgr.importUserData(validJson, settings, ImportLimits{}, true).isErr());
    REQUIRE(settings.empty());
    SqlitePlaylistStore plStore(db);
    REQUIRE(plStore.listPlaylists().value().empty());
}

TEST_CASE("Slice 095: Delete all library data, resetApp, and backup pruning",
          "[catalog][data_portability]") {
    TempDirGuard guard("aurora_slice095_test");
    const auto dbPath = guard.dir / "catalog.db";
    const auto thumbDir = guard.dir / "thumbs";
    const auto settingsFile = guard.dir / "settings.json";
    const auto backupDir = guard.dir / "backups";
    std::filesystem::create_directories(thumbDir);
    std::filesystem::create_directories(backupDir);
    {
        std::ofstream(thumbDir / "t1.png") << "img";
    }
    {
        std::ofstream(settingsFile) << "{}";
    }

    for (int i = 0; i < 5; ++i) {
        std::ofstream(backupDir / ("catalog_" + std::to_string(i) + ".bak")) << "bak";
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }

    auto dbRes = SqliteDatabase::open(dbPath);
    REQUIRE(dbRes.isOk());
    auto db = std::move(dbRes.value());
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());

    SqliteMediaRepository mediaRepo(db);
    MediaItemRecord item;
    item.locatorValue = "file:///a.mp4";
    item.locatorHash = "ha";
    REQUIRE(mediaRepo.upsert(item).isOk());

    DataPortabilityManager mgr(db);
    REQUIRE(mgr.deleteAllLibraryData(thumbDir).isOk());
    REQUIRE_FALSE(std::filesystem::exists(thumbDir));
    REQUIRE(mediaRepo.findByLocatorHash("ha").value().has_value() == false);

    auto pruned = DataPortabilityManager::pruneBackups(backupDir, 2);
    REQUIRE(pruned.isOk());
    REQUIRE(pruned.value() == 3);

    REQUIRE(mgr.resetApp(dbPath, thumbDir, settingsFile, backupDir).isOk());
    REQUIRE_FALSE(std::filesystem::exists(dbPath));
    REQUIRE_FALSE(std::filesystem::exists(settingsFile));
    REQUIRE_FALSE(std::filesystem::exists(backupDir));
}
