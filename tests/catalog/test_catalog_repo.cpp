#include "aurora/catalog/CatalogRepositories.hpp"
#include "aurora/catalog/CatalogSchema.hpp"
#include "aurora/persistence/MigrationRunner.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <iostream>
#include <string>

using aurora::catalog::CatalogMediaKind;
using aurora::catalog::catalogSchemaMigrations;
using aurora::catalog::LibraryRootRecord;
using aurora::catalog::MediaItemRecord;
using aurora::catalog::MediaMetadataRecord;
using aurora::catalog::SqliteBookmarkRepository;
using aurora::catalog::SqliteLibraryRootRepository;
using aurora::catalog::SqliteMediaRepository;
using aurora::catalog::SqliteWatchStateRepository;
using aurora::catalog::WatchStateRecord;
using aurora::persistence::MigrationRunner;
using aurora::persistence::SqliteDatabase;
using aurora::persistence::SqliteTransaction;

namespace {

std::string explainPlan(SqliteDatabase& db, std::string_view sql) {
    auto stmtRes = db.prepare("EXPLAIN QUERY PLAN " + std::string(sql));
    REQUIRE(stmtRes.isOk());
    std::string out;
    while (true) {
        auto st = stmtRes.value().step();
        REQUIRE(st.isOk());
        if (!st.value())
            break;
        out += stmtRes.value().columnText(3) + "\n";
    }
    return out;
}

} // namespace

TEST_CASE("Slice 085: schema v1 CRUD, cascade delete, Unicode, and history minimization",
          "[catalog][catalog_repo]") {
    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto& db = dbRes.value();
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());

    SqliteLibraryRootRepository roots(db);
    SqliteMediaRepository media(db);
    SqliteWatchStateRepository watchDisabled(db, false);
    SqliteWatchStateRepository watchEnabled(db, true);
    SqliteBookmarkRepository bookmarks(db);

    const auto rootId =
        roots.insert(LibraryRootRecord{0, 0, "file:///media/Movies", "Movies", true, 1000, 1000});
    REQUIRE(rootId.isOk());

    const std::string unicodeRel = "アニメ/長いタイトル_" + std::string(512, 'x') + ".mkv";
    const auto mediaId = media.upsert(
        MediaItemRecord{0, rootId.value(), 0, "", "hash-unicode-1", unicodeRel, 1234567, 2000,
                        CatalogMediaKind::Video, std::nullopt, 2000, 2000});
    REQUIRE(mediaId.isOk());

    REQUIRE(media
                .upsertMetadata(MediaMetadataRecord{mediaId.value(), "日本語タイトル", "Artist",
                                                    "Album", 90000, "h264", "aac", 1920, 1080, 2,
                                                    "[]", "{}", "", 2000})
                .isOk());

    // Data-minimization: watch state ignored when history is disabled.
    REQUIRE(watchDisabled.upsert(WatchStateRecord{mediaId.value(), 5000, 90000, 1, false, 3000})
                .isOk());
    REQUIRE_FALSE(watchDisabled.findByMediaId(mediaId.value()).value().has_value());

    // Enabled history persists watch state and bookmarks.
    REQUIRE(
        watchEnabled.upsert(WatchStateRecord{mediaId.value(), 5000, 90000, 1, false, 3000}).isOk());
    REQUIRE(watchEnabled.findByMediaId(mediaId.value()).value().has_value());
    REQUIRE(bookmarks.add({0, mediaId.value(), 15000, "Intro", 3000}).isOk());

    // Cascade delete when root is removed removes media, metadata, watch_state, and bookmarks.
    REQUIRE(roots.removeById(rootId.value()).isOk());
    REQUIRE_FALSE(media.findByLocatorHash("hash-unicode-1").value().has_value());
    REQUIRE_FALSE(media.findMetadata(mediaId.value()).value().has_value());
    REQUIRE_FALSE(watchEnabled.findByMediaId(mediaId.value()).value().has_value());
    REQUIRE(bookmarks.listForMedia(mediaId.value()).value().empty());
}

TEST_CASE("Slice 085: EXPLAIN QUERY PLAN uses indexes and 100k-row insert/query benchmark",
          "[catalog][catalog_repo]") {
    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto& db = dbRes.value();
    REQUIRE(MigrationRunner::migrateUp(db, catalogSchemaMigrations()).isOk());

    // Verify EXPLAIN QUERY PLAN uses indexes on main queries.
    const std::string p1 = explainPlan(db, "SELECT id FROM media_item WHERE locator_hash = 'abc';");
    REQUIRE(p1.find("INDEX") != std::string::npos);

    const std::string p2 = explainPlan(
        db, "SELECT id FROM media_item WHERE media_kind = 1 AND tombstone_at_ms IS NULL LIMIT 50;");
    REQUIRE(p2.find("INDEX") != std::string::npos);

    const std::string p3 =
        explainPlan(db, "SELECT media_id FROM watch_state ORDER BY last_played_ms DESC LIMIT 20;");
    REQUIRE(p3.find("INDEX") != std::string::npos);

    // 100k-row batched insert & paged query benchmark.
    const auto t0 = std::chrono::steady_clock::now();
    SqliteTransaction txn(db);
    REQUIRE(txn.begin().isOk());
    auto ins = db.prepare(
        "INSERT INTO media_item(locator_kind, locator_value, locator_hash, relative_path, "
        "file_size_bytes, mtime_ms, media_kind, created_at_ms, updated_at_ms) "
        "VALUES(0, ?1, ?2, ?3, 1024, 1000, 1, 1000, 1000);");
    REQUIRE(ins.isOk());
    for (int i = 0; i < 100000; ++i) {
        const std::string hash = "h_" + std::to_string(i);
        REQUIRE(ins.value().bindText(1, hash).isOk());
        REQUIRE(ins.value().bindText(2, hash).isOk());
        REQUIRE(ins.value().bindText(3, hash).isOk());
        REQUIRE(ins.value().step().isOk());
        REQUIRE(ins.value().reset().isOk());
    }
    REQUIRE(txn.commit().isOk());
    const auto t1 = std::chrono::steady_clock::now();

    SqliteMediaRepository media(db);
    const auto page = media.listByKindPaged(CatalogMediaKind::Video, 50, 50000);
    REQUIRE(page.isOk());
    REQUIRE(page.value().size() == 50);
    const auto t2 = std::chrono::steady_clock::now();

    const auto insertMs = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
    const auto queryUs = std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count();
    std::cout << "[Slice 085 Benchmark] 100k insert: " << insertMs
              << " ms, paged query: " << queryUs << " us\n";
}
