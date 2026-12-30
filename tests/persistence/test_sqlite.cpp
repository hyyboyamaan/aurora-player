#include "aurora/persistence/MigrationRunner.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

using aurora::persistence::MigrationRunner;
using aurora::persistence::MigrationStep;
using aurora::persistence::SqliteConfig;
using aurora::persistence::SqliteDatabase;
using aurora::persistence::SqliteOpenMode;
using aurora::persistence::SqliteTransaction;

namespace {

std::filesystem::path makeTempDbPath(const std::string& name) {
    const auto dir = std::filesystem::temp_directory_path() / "aurora_sqlite_tests";
    std::filesystem::create_directories(dir);
    return dir / name;
}

void cleanupDbFiles(const std::filesystem::path& dbPath) {
    std::error_code ec;
    std::filesystem::remove(dbPath, ec);
    std::filesystem::remove(dbPath.string() + "-wal", ec);
    std::filesystem::remove(dbPath.string() + "-shm", ec);
}

} // namespace

TEST_CASE("Slice 084: pinned SQLite version, FTS5, and parameterized RAII queries",
          "[persistence][sqlite]") {
    REQUIRE(SqliteDatabase::sqliteVersion() == "3.55.0");

    auto dbRes = SqliteDatabase::openInMemory();
    REQUIRE(dbRes.isOk());
    auto& db = dbRes.value();

    REQUIRE(db.execute("CREATE VIRTUAL TABLE items_fts USING fts5(title);").isOk());
    auto ins = db.prepare("INSERT INTO items_fts(title) VALUES(?1);");
    REQUIRE(ins.isOk());
    REQUIRE(ins.value().bindText(1, "Aurora Media Player").isOk());
    REQUIRE(ins.value().step().isOk());

    auto qry = db.prepare("SELECT title FROM items_fts WHERE items_fts MATCH ?1;");
    REQUIRE(qry.isOk());
    REQUIRE(qry.value().bindText(1, "Aurora").isOk());
    auto row = qry.value().step();
    REQUIRE(row.isOk());
    REQUIRE(row.value());
    REQUIRE(qry.value().columnText(0) == "Aurora Media Player");
}

TEST_CASE("Slice 084: forward migrations, backup, rollback, and checksum tampering",
          "[persistence][sqlite]") {
    const auto dbPath = makeTempDbPath("migrations.db");
    const auto backupPath = makeTempDbPath("migrations.backup.db");
    cleanupDbFiles(dbPath);
    cleanupDbFiles(backupPath);

    const std::vector<MigrationStep> v1{
        {1, "create_t1", "CREATE TABLE t1(id INTEGER PRIMARY KEY, name TEXT NOT NULL);"},
    };
    const std::vector<MigrationStep> v2{
        {1, "create_t1", "CREATE TABLE t1(id INTEGER PRIMARY KEY, name TEXT NOT NULL);"},
        {2, "create_t2",
         "CREATE TABLE t2(id INTEGER PRIMARY KEY, t1_id INTEGER REFERENCES t1(id));"},
    };

    {
        auto dbRes = SqliteDatabase::open(dbPath);
        REQUIRE(dbRes.isOk());
        auto& db = dbRes.value();

        // Fresh install to v1
        auto m1 = MigrationRunner::migrateUp(db, v1);
        REQUIRE(m1.isOk());
        REQUIRE(m1.value() == 1);
        REQUIRE(MigrationRunner::currentVersion(db).value() == 1);

        // Upgrade v1 -> v2 with backup
        auto m2 = MigrationRunner::migrateUp(db, v2, backupPath);
        REQUIRE(m2.isOk());
        REQUIRE(m2.value() == 1);
        REQUIRE(MigrationRunner::currentVersion(db).value() == 2);
        REQUIRE(std::filesystem::exists(backupPath));

        // Tampered v1 SQL must be rejected
        std::vector<MigrationStep> tampered = v2;
        tampered[0].sql = "CREATE TABLE t1(id INTEGER PRIMARY KEY);";
        auto tRes = MigrationRunner::migrateUp(db, tampered);
        REQUIRE(tRes.isErr());

        // Failed v3 migration must roll back cleanly and keep version at 2
        std::vector<MigrationStep> failingV3 = v2;
        failingV3.push_back({3, "bad_sql", "CREATE TABLE t3(id INTEGER); INVALID SQL SYNTAX;"});
        auto fRes = MigrationRunner::migrateUp(db, failingV3);
        REQUIRE(fRes.isErr());
        REQUIRE(MigrationRunner::currentVersion(db).value() == 2);
    }

    cleanupDbFiles(dbPath);
    cleanupDbFiles(backupPath);
}

TEST_CASE("Slice 084: corrupted file quarantine/rebuild and concurrent read/write",
          "[persistence][sqlite]") {
    const auto dbPath = makeTempDbPath("corrupt_and_concurrent.db");
    cleanupDbFiles(dbPath);

    // Write garbage bytes to simulate corruption
    {
        std::ofstream out(dbPath, std::ios::binary | std::ios::trunc);
        out << "NOT A VALID SQLITE DATABASE FILE 1234567890";
    }

    bool recovered = false;
    {
        auto dbRes = SqliteDatabase::openWithIntegrityRecovery(dbPath, {}, &recovered);
        REQUIRE(dbRes.isOk());
        REQUIRE(recovered);
        auto& writer = dbRes.value();
        REQUIRE(writer.execute("CREATE TABLE items(id INTEGER PRIMARY KEY, val INTEGER);").isOk());

        SqliteTransaction txn(writer);
        REQUIRE(txn.begin().isOk());
        auto ins = writer.prepare("INSERT INTO items(val) VALUES(?1);");
        REQUIRE(ins.isOk());
        REQUIRE(ins.value().bindInt64(1, 42).isOk());
        REQUIRE(ins.value().step().isOk());
        REQUIRE(txn.commit().isOk());

        // Separate read-only connection on a worker thread (never sharing connections)
        int readValue = 0;
        std::thread readerThread([&dbPath, &readValue]() {
            auto rRes = SqliteDatabase::open(
                dbPath, SqliteConfig{SqliteOpenMode::ReadOnly, 5000, true, true});
            if (rRes.isOk()) {
                auto q = rRes.value().prepare("SELECT val FROM items LIMIT 1;");
                if (q.isOk()) {
                    auto st = q.value().step();
                    if (st.isOk() && st.value()) {
                        readValue = static_cast<int>(q.value().columnInt64(0));
                    }
                }
            }
        });
        readerThread.join();
        REQUIRE(readValue == 42);
    }

    // Clean up quarantined files
    const auto parent = dbPath.parent_path();
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(parent, ec)) {
        if (entry.path().filename().string().find("corrupt_and_concurrent.db") !=
            std::string::npos) {
            std::filesystem::remove(entry.path(), ec);
        }
    }
}
