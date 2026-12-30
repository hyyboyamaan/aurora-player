#include "aurora/catalog/BookmarkService.hpp"
#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/catalog/CatalogSchema.hpp"
#include "aurora/persistence/MigrationRunner.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>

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

} // namespace

TEST_CASE("Slice 097: BookmarkService CRUD, duplicate positions, Unicode/length limits, cascade",
          "[catalog][bookmarks]") {
    auto db = openMigratedMemoryDb();
    SqliteMediaRepository mediaRepo(db);
    MediaItemRecord m;
    m.locatorValue = "file:///movies/demo.mkv";
    m.locatorHash = "hash_bm_1";
    const auto mid = mediaRepo.upsert(m).value();

    BookmarkService svc(db);
    const std::string longLabel(300, 'A');
    const std::string longNote(800, 'B');
    const auto b1 = svc.addBookmark(mid, 12000, longLabel, longNote, 1000).value();
    const auto b2 =
        svc.addBookmark(mid, 12000, "Scene \xF0\x9F\x8E\xAC", "Note \x01ok", 2000).value();

    auto list = svc.listForMedia(mid).value();
    REQUIRE(list.size() == 2);
    REQUIRE(list[0].id == b1);
    REQUIRE(list[0].label.size() == BookmarkService::kMaxLabelBytes);
    REQUIRE(list[0].note.size() == BookmarkService::kMaxNoteBytes);
    REQUIRE(list[1].id == b2);
    REQUIRE(list[1].label == "Scene \xF0\x9F\x8E\xAC");
    REQUIRE(list[1].note == "Note ok");

    // Relocation fallback via hash.
    auto byHash = svc.listByLocatorOrHash("hash_bm_1", "file:///moved/path.mkv").value();
    REQUIRE(byHash.size() == 2);

    // Rename & delete.
    REQUIRE(svc.renameBookmark(b1, "Renamed", "Updated note").isOk());
    REQUIRE(svc.deleteBookmark(b2).isOk());
    auto afterEdit = svc.listForMedia(mid).value();
    REQUIRE(afterEdit.size() == 1);
    REQUIRE(afterEdit[0].label == "Renamed");
    REQUIRE(afterEdit[0].note == "Updated note");

    // Deletion cascade when media is removed.
    auto delStmt = db.prepare("DELETE FROM media_item WHERE id = ?1;");
    REQUIRE(delStmt.isOk());
    REQUIRE(delStmt.value().bindInt64(1, mid).isOk());
    REQUIRE(delStmt.value().step().isOk());
    REQUIRE(svc.listForMedia(mid).value().empty());
}
