#include "aurora/catalog/CatalogSchema.hpp"
#include "aurora/catalog/CatalogSearch.hpp"
#include "aurora/persistence/MigrationRunner.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <chrono>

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

std::int64_t addItem(SqliteMediaRepository& repo, std::int64_t rootId, const std::string& hash,
                     const std::string& relPath, CatalogMediaKind kind, const std::string& title,
                     const std::string& artist, const std::string& album, std::int64_t durationMs,
                     const std::string& vCodec, const std::string& aCodec, std::int32_t width,
                     std::int32_t height, std::int64_t createdAtMs) {
    MediaItemRecord item;
    item.rootId = rootId;
    item.locatorKind = 0;
    item.locatorValue = "file:///lib/" + relPath;
    item.locatorHash = hash;
    item.relativePath = relPath;
    item.mediaKind = kind;
    item.createdAtMs = createdAtMs;
    item.updatedAtMs = createdAtMs;
    auto idRes = repo.upsert(item);
    REQUIRE(idRes.isOk());

    MediaMetadataRecord meta;
    meta.mediaId = idRes.value();
    meta.title = title;
    meta.artist = artist;
    meta.album = album;
    meta.durationMs = durationMs;
    meta.videoCodec = vCodec;
    meta.audioCodec = aCodec;
    meta.width = width;
    meta.height = height;
    meta.extractedAtMs = createdAtMs;
    REQUIRE(repo.upsertMetadata(meta).isOk());
    return idRes.value();
}

} // namespace

TEST_CASE("Slice 093: FTS5 search, Unicode diacritics, hostile queries, and filters",
          "[catalog][library_search]") {
    auto db = openMigratedMemoryDb();
    SqliteLibraryRootRepository rootRepo(db);
    const auto r1 =
        rootRepo.insert(LibraryRootRecord{0, 0, "file:///r1", "Root1", true, 1, 1}).value();
    SqliteMediaRepository mediaRepo(db);
    SqliteWatchStateRepository watchRepo(db, true);

    const auto id1 = addItem(mediaRepo, r1, "h1", "movies/Cafe_Amelie.mkv", CatalogMediaKind::Video,
                             "Caf\xC3\xA9 Am\xC3\xA9lie", "Yann Tiersen", "Soundtrack", 7200000,
                             "hevc", "aac", 1920, 1080, 1000);
    const auto id2 =
        addItem(mediaRepo, r1, "h2", "music/symphony_9.flac", CatalogMediaKind::Audio,
                "Symphony No. 9", "Beethoven", "Classics", 4200000, "", "flac", 0, 0, 2000);
    REQUIRE(watchRepo.upsert(WatchStateRecord{id1, 10000, 7200000, 0, false, 5000}).isOk());
    REQUIRE(watchRepo.upsert(WatchStateRecord{id2, 4200000, 4200000, 1, true, 6000}).isOk());

    CatalogSearchEngine engine(db);

    // Diacritic-insensitive Unicode search + highlight spans.
    SearchFilter f1;
    f1.query = "cafe";
    auto res1 = engine.search(f1);
    REQUIRE(res1.isOk());
    REQUIRE(res1.value().size() == 1);
    REQUIRE(res1.value()[0].item.id == id1);

    SearchFilter fTitle;
    fTitle.query = "symphony";
    auto resTitle = engine.search(fTitle);
    REQUIRE(resTitle.isOk());
    REQUIRE(resTitle.value().size() == 1);
    REQUIRE_FALSE(resTitle.value()[0].titleHighlights.empty());
    REQUIRE(resTitle.value()[0].titleHighlights[0].start == 0);
    REQUIRE(resTitle.value()[0].titleHighlights[0].length == 8);

    // Hostile / special-character / FTS-operator queries never fail or inject.
    for (const char* hostile :
         {"", "   ", "\"\"***", "NEAR(a,b) OR NOT -title:\"x\"", "'; DROP TABLE media_item; --"}) {
        SearchFilter fh;
        fh.query = hostile;
        auto rh = engine.search(fh);
        REQUIRE(rh.isOk());
    }

    // Faceted filters: kind, resolution, codec, watched state, duration.
    SearchFilter fVideo;
    fVideo.mediaKind = CatalogMediaKind::Video;
    fVideo.minWidth = 1920;
    fVideo.videoCodec = "HEVC";
    fVideo.watched = WatchedFilter::InProgress;
    auto rv = engine.search(fVideo);
    REQUIRE(rv.isOk());
    REQUIRE(rv.value().size() == 1);
    REQUIRE(rv.value()[0].item.id == id1);

    // Cancellation token.
    std::atomic<bool> cancel{true};
    auto rc = engine.search(SearchFilter{}, &cancel);
    REQUIRE(rc.isErr());
}

TEST_CASE("Slice 093: FTS5 search latency benchmark on 100k rows (<100ms)",
          "[catalog][library_search]") {
    auto db = openMigratedMemoryDb();
    SqliteLibraryRootRepository rootRepo(db);
    const auto r1 =
        rootRepo.insert(LibraryRootRecord{0, 0, "file:///bench", "Bench", true, 1, 1}).value();

    SqliteTransaction tx(db);
    REQUIRE(tx.begin().isOk());
    auto insMedia =
        db.prepare("INSERT INTO media_item(root_id, locator_kind, locator_value, locator_hash, "
                   "relative_path, media_kind, created_at_ms, updated_at_ms) "
                   "VALUES(?1, 0, ?2, ?3, ?4, 1, 1000, 1000);");
    REQUIRE(insMedia.isOk());
    auto insMeta = db.prepare("INSERT INTO metadata(media_id, title, artist, album, duration_ms) "
                              "VALUES(?1, ?2, 'Artist', 'Album', 120000);");
    REQUIRE(insMeta.isOk());

    for (int i = 0; i < 100000; ++i) {
        const std::string idx = std::to_string(i);
        const std::string hash = "hash_" + idx;
        const std::string rel = "dir/item_" + idx + ".mp4";
        const std::string title = (i == 77777) ? "Aurora Nebula Special" : ("Catalog Video " + idx);

        REQUIRE(insMedia.value().reset().isOk());
        REQUIRE(insMedia.value().bindInt64(1, r1).isOk());
        REQUIRE(insMedia.value().bindText(2, "file:///" + rel).isOk());
        REQUIRE(insMedia.value().bindText(3, hash).isOk());
        REQUIRE(insMedia.value().bindText(4, rel).isOk());
        REQUIRE(insMedia.value().step().isOk());

        const auto rowId = db.lastInsertRowId();
        REQUIRE(insMeta.value().reset().isOk());
        REQUIRE(insMeta.value().bindInt64(1, rowId).isOk());
        REQUIRE(insMeta.value().bindText(2, title).isOk());
        REQUIRE(insMeta.value().step().isOk());
    }
    REQUIRE(tx.commit().isOk());

    CatalogSearchEngine engine(db);
    SearchFilter f;
    f.query = "Nebula";

    const auto start = std::chrono::steady_clock::now();
    auto res = engine.search(f);
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::steady_clock::now() - start)
                               .count();
    REQUIRE(res.isOk());
    REQUIRE(res.value().size() == 1);
    REQUIRE(res.value()[0].metadata.title == "Aurora Nebula Special");
    REQUIRE(elapsedMs < 100);
}
