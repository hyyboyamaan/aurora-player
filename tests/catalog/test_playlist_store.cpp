#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/catalog/CatalogSchema.hpp"
#include "aurora/catalog/SqlitePlaylistStore.hpp"
#include "aurora/persistence/MigrationRunner.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <catch2/catch_test_macros.hpp>
#include <vector>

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

std::int64_t insertMedia(SqliteMediaRepository& repo, const std::string& hash,
                         const std::string& title) {
    MediaItemRecord item;
    item.locatorKind = 0;
    item.locatorValue = "file:///pl/" + hash + ".mp3";
    item.locatorHash = hash;
    item.relativePath = hash + ".mp3";
    item.mediaKind = CatalogMediaKind::Audio;
    item.createdAtMs = 1000;
    item.updatedAtMs = 1000;
    auto idRes = repo.upsert(item);
    REQUIRE(idRes.isOk());

    MediaMetadataRecord meta;
    meta.mediaId = idRes.value();
    meta.title = title;
    meta.durationMs = 180000;
    meta.extractedAtMs = 1000;
    REQUIRE(repo.upsertMetadata(meta).isOk());
    return idRes.value();
}

} // namespace

TEST_CASE(
    "Slice 094: SqlitePlaylistStore CRUD, gapped reorder, M3U, smart playlists, queue restore",
    "[catalog][playlist_store]") {
    auto db = openMigratedMemoryDb();
    SqliteMediaRepository mediaRepo(db);
    const auto m1 = insertMedia(mediaRepo, "m1", "Track 1");
    const auto m2 = insertMedia(mediaRepo, "m2", "Track 2");
    const auto m3 = insertMedia(mediaRepo, "m3", "Track 3");

    SqlitePlaylistStore store(db);
    const auto p1 = store.createPlaylist("Roadtrip", 1000).value();
    REQUIRE(store.renamePlaylist(p1, "Roadtrip Mix", 2000).isOk());

    const auto e1 = store.addEntry(p1, m1).value();
    const auto e2 = store.addEntry(p1, m2).value();
    const auto e3 = store.addEntry(p1, m3).value();

    // Move e3 to index 0, then e1 to index 2.
    REQUIRE(store.moveEntry(p1, e3, 0).isOk());
    auto entries = store.listEntries(p1).value();
    REQUIRE(entries.size() == 3);
    REQUIRE(entries[0].entryId == e3);
    REQUIRE(entries[1].entryId == e1);
    REQUIRE(entries[2].entryId == e2);

    // Export M3U and import into a second playlist.
    auto m3uRes = store.exportPlaylistToM3u(p1);
    REQUIRE(m3uRes.isOk());
    REQUIRE(m3uRes.value().find("#EXTM3U") == 0);
    const auto p2 = store.createPlaylist("Imported", 3000).value();
    auto impRes = store.importM3uIntoPlaylist(p2, m3uRes.value(), 3000);
    REQUIRE(impRes.isOk());
    REQUIRE(impRes.value() == 3);
    REQUIRE(store.listEntries(p2).value().size() == 3);

    // Smart playlist.
    const auto sp1 =
        store.createSmartPlaylist("Unwatched 4K", R"({"minWidth":3840})", 4000).value();
    REQUIRE(store.listSmartPlaylists().value().size() == 1);
    REQUIRE(store.deleteSmartPlaylist(sp1).isOk());
    REQUIRE(store.listSmartPlaylists().value().empty());

    // Queue save + restore with missing media (deleted from media_item -> ON DELETE SET NULL).
    SavedQueueState qState;
    qState.activeIndex = 1;
    qState.positionMs = 45000;
    qState.updatedAtMs = 5000;
    qState.entries = {
        {m1, "file:///pl/m1.mp3", "m1", "Track 1", true},
        {m2, "file:///pl/m2.mp3", "m2", "Track 2", true},
    };
    REQUIRE(store.saveQueueState(qState).isOk());

    // Delete m2 from media_item -> playlist_entry cascades, saved_queue_entry marks unavailable.
    auto delStmt = db.prepare("DELETE FROM media_item WHERE id = ?1;");
    REQUIRE(delStmt.isOk());
    REQUIRE(delStmt.value().bindInt64(1, m2).isOk());
    REQUIRE(delStmt.value().step().isOk());

    auto restored = store.restoreQueueState().value();
    REQUIRE(restored.entries.size() == 2);
    REQUIRE(restored.entries[0].isAvailable);
    REQUIRE_FALSE(restored.entries[1].isAvailable);
    REQUIRE(restored.activeIndex == 1);
    REQUIRE(restored.positionMs == 45000);

    // Cascade delete playlist removes its entries.
    REQUIRE(store.deletePlaylist(p1).isOk());
    REQUIRE(store.listEntries(p1).value().empty());
}

TEST_CASE("Slice 094: SqlitePlaylistStore 10k-entry playlist and repeated reorder stress",
          "[catalog][playlist_store]") {
    auto db = openMigratedMemoryDb();
    SqliteMediaRepository mediaRepo(db);
    std::vector<std::int64_t> ids;
    ids.reserve(10000);

    SqliteTransaction tx(db);
    REQUIRE(tx.begin().isOk());
    auto insMedia = db.prepare(
        "INSERT INTO media_item(locator_kind, locator_value, locator_hash, relative_path, "
        "media_kind, created_at_ms, updated_at_ms) VALUES(0, ?1, ?2, ?3, 2, 1000, 1000);");
    REQUIRE(insMedia.isOk());
    for (int i = 0; i < 10000; ++i) {
        const std::string s = std::to_string(i);
        REQUIRE(insMedia.value().reset().isOk());
        REQUIRE(insMedia.value().bindText(1, "file:///10k/" + s + ".flac").isOk());
        REQUIRE(insMedia.value().bindText(2, "h10k_" + s).isOk());
        REQUIRE(insMedia.value().bindText(3, s + ".flac").isOk());
        REQUIRE(insMedia.value().step().isOk());
        ids.push_back(db.lastInsertRowId());
    }
    REQUIRE(tx.commit().isOk());

    SqlitePlaylistStore store(db);
    const auto pid = store.createPlaylist("Mega 10k", 1000).value();
    REQUIRE(store.addEntriesBatch(pid, ids).isOk());

    auto entries = store.listEntries(pid).value();
    REQUIRE(entries.size() == 10000);

    // Force gap exhaustion at index 1 to exercise compaction + midpoints.
    const auto movedId = entries[9999].entryId;
    for (int r = 0; r < 16; ++r) {
        REQUIRE(store.moveEntry(pid, movedId, 1).isOk());
    }
    auto afterMove = store.listEntries(pid).value();
    REQUIRE(afterMove.size() == 10000);
    REQUIRE(afterMove[1].entryId == movedId);
}
