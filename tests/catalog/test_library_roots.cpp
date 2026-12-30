#include "aurora/catalog/CatalogSchema.hpp"
#include "aurora/catalog/LibraryRoots.hpp"
#include "aurora/persistence/MigrationRunner.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <set>
#include <string>

using aurora::catalog::CatalogMediaKind;
using aurora::catalog::catalogSchemaMigrations;
using aurora::catalog::IRootPathValidator;
using aurora::catalog::LibraryRootAddRequest;
using aurora::catalog::LibraryRootRemoveOptions;
using aurora::catalog::LibraryRoots;
using aurora::catalog::MediaItemRecord;
using aurora::catalog::SqliteMediaRepository;
using aurora::catalog::SqliteWatchStateRepository;
using aurora::catalog::WatchStateRecord;
using aurora::persistence::MigrationRunner;
using aurora::persistence::SqliteDatabase;

namespace {

class MockRootPathValidator final : public IRootPathValidator {
  public:
    bool existsAndReadable(std::string_view rootUri) const override {
        return readablePaths.count(normalizeForComparison(rootUri)) > 0;
    }

    bool isSystemDirectory(std::string_view rootUri) const override {
        const std::string n = normalizeForComparison(rootUri);
        return n == "/" || n == "/etc" || n == "C:/Windows";
    }

    std::string normalizeForComparison(std::string_view rootUri) const override {
        std::string s(rootUri);
        std::replace(s.begin(), s.end(), '\\', '/');
        while (s.size() > 1 && s.back() == '/')
            s.pop_back();
        return s;
    }

    std::set<std::string> readablePaths;
};

} // namespace

TEST_CASE("Slice 087: consent enforcement, system dir & nested root rejection, unavailable media",
          "[catalog][library_roots]") {
    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto& db = dbRes.value();
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());

    MockRootPathValidator validator;
    validator.readablePaths.insert("/media/movies");
    validator.readablePaths.insert("/media/movies/anime");
    validator.readablePaths.insert("/mnt/usb_drive");

    bool stopAllCalled = false;
    LibraryRoots roots(db, validator, nullptr, [&stopAllCalled]() { stopAllCalled = true; });
    REQUIRE_FALSE(LibraryRoots::consentNotice().empty());

    // Consent required.
    REQUIRE(roots.addRoot({0, "/media/movies", "Movies", false, 1000}).isErr());
    // System directory rejected.
    REQUIRE(roots.addRoot({0, "/etc", "Etc", true, 1000}).isErr());

    const auto mId = roots.addRoot({0, "/media/movies", "Movies", true, 1000});
    REQUIRE(mId.isOk());

    // Nested child & duplicate rejected.
    REQUIRE(roots.addRoot({0, "/media/movies/anime", "Anime", true, 1000}).isErr());
    REQUIRE(roots.addRoot({0, "/media/movies/", "Movies2", true, 1000}).isErr());

    // Removable drive availability handled gracefully.
    const auto usbId = roots.addRoot({0, "/mnt/usb_drive", "USB", true, 1000});
    REQUIRE(usbId.isOk());
    REQUIRE(roots.isRootAvailable(usbId.value()).value());
    validator.readablePaths.erase("/mnt/usb_drive");
    REQUIRE_FALSE(roots.isRootAvailable(usbId.value()).value());

    // Master "Library off" switch stops all watchers/scanners.
    roots.setLibraryEnabled(false);
    REQUIRE_FALSE(roots.libraryEnabled());
    REQUIRE(stopAllCalled);
}

TEST_CASE("Slice 087: root removal cancels active scan and honors keepWatchHistory",
          "[catalog][library_roots]") {
    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto& db = dbRes.value();
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());

    MockRootPathValidator validator;
    validator.readablePaths.insert("/media/shows");
    std::int64_t cancelledRoot = 0;
    LibraryRoots roots(db, validator, [&cancelledRoot](std::int64_t id) { cancelledRoot = id; });

    const auto rootId = roots.addRoot({0, "/media/shows", "Shows", true, 1000}).value();
    SqliteMediaRepository media(db);
    SqliteWatchStateRepository watch(db, true);

    const auto unwatchedId =
        media
            .upsert(MediaItemRecord{0, rootId, 0, "", "h-unwatched", "ep1.mkv", 100, 100,
                                    CatalogMediaKind::Video, std::nullopt, 100, 100})
            .value();
    const auto watchedId =
        media
            .upsert(MediaItemRecord{0, rootId, 0, "", "h-watched", "ep2.mkv", 100, 100,
                                    CatalogMediaKind::Video, std::nullopt, 100, 100})
            .value();
    REQUIRE(watch.upsert(WatchStateRecord{watchedId, 5000, 10000, 1, false, 2000}).isOk());

    REQUIRE(roots.removeRoot(rootId, LibraryRootRemoveOptions{true}).isOk());
    REQUIRE(cancelledRoot == rootId);
    REQUIRE_FALSE(media.findByLocatorHash("h-unwatched").value().has_value());
    REQUIRE(media.findByLocatorHash("h-watched").value().has_value());
    REQUIRE(watch.findByMediaId(watchedId).value().has_value());
    (void)unwatchedId;
}
