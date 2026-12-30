#include "aurora/persistence/MigrationRunner.hpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace aurora::persistence {
namespace {

using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;

} // namespace

std::string MigrationRunner::computeChecksum(std::string_view sql) {
    // Deterministic 64-bit FNV-1a checksum to detect edited/tampered migrations.
    std::uint64_t hash = 14695981039346656037ULL;
    for (const char c : sql) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 1099511628211ULL;
    }
    std::ostringstream out;
    out << std::hex << std::setw(16) << std::setfill('0') << hash;
    return out.str();
}

Result<std::int64_t> MigrationRunner::currentVersion(const SqliteDatabase& db) {
    auto stmtRes = db.prepare("PRAGMA user_version;");
    if (stmtRes.isErr()) {
        return Result<std::int64_t>::err(stmtRes.error());
    }
    auto stepRes = stmtRes.value().step();
    if (stepRes.isErr() || !stepRes.value()) {
        return Result<std::int64_t>::err(
            Error{ErrorCode::PersistenceQueryFailed, "Failed to read PRAGMA user_version"});
    }
    return Result<std::int64_t>::ok(stmtRes.value().columnInt64(0));
}

Result<int>
MigrationRunner::migrateUp(SqliteDatabase& db, const std::vector<MigrationStep>& steps,
                           const std::optional<std::filesystem::path>& backupBeforeMigratePath) {
    if (auto tblRes = db.execute("CREATE TABLE IF NOT EXISTS schema_migrations ("
                                 "version INTEGER PRIMARY KEY, "
                                 "name TEXT NOT NULL, "
                                 "checksum TEXT NOT NULL, "
                                 "applied_at_ms INTEGER NOT NULL);");
        tblRes.isErr()) {
        return Result<int>::err(tblRes.error());
    }

    std::vector<MigrationStep> sorted = steps;
    std::sort(sorted.begin(), sorted.end(),
              [](const MigrationStep& a, const MigrationStep& b) { return a.version < b.version; });

    // Verify checksums of already-applied migrations first.
    for (const auto& step : sorted) {
        auto checkStmt = db.prepare("SELECT checksum FROM schema_migrations WHERE version = ?1;");
        if (checkStmt.isErr()) {
            return Result<int>::err(checkStmt.error());
        }
        if (auto b = checkStmt.value().bindInt64(1, step.version); b.isErr()) {
            return Result<int>::err(b.error());
        }
        auto hasRow = checkStmt.value().step();
        if (hasRow.isErr()) {
            return Result<int>::err(hasRow.error());
        }
        if (hasRow.value()) {
            const std::string stored = checkStmt.value().columnText(0);
            const std::string expected = computeChecksum(step.sql);
            if (stored != expected) {
                return Result<int>::err(Error{ErrorCode::PersistenceMigrationFailed,
                                              "Migration checksum mismatch for version " +
                                                  std::to_string(step.version)});
            }
        }
    }

    auto verRes = currentVersion(db);
    if (verRes.isErr()) {
        return Result<int>::err(verRes.error());
    }
    const std::int64_t startVersion = verRes.value();

    bool hasPending = false;
    for (const auto& step : sorted) {
        if (step.version > startVersion) {
            hasPending = true;
            break;
        }
    }
    if (hasPending && backupBeforeMigratePath.has_value()) {
        if (auto bkp = SqliteDatabase::backupToFile(db, *backupBeforeMigratePath); bkp.isErr()) {
            return Result<int>::err(bkp.error());
        }
    }

    int appliedCount = 0;
    for (const auto& step : sorted) {
        if (step.version <= startVersion) {
            continue;
        }
        SqliteTransaction txn(db, true);
        if (auto b = txn.begin(); b.isErr()) {
            return Result<int>::err(b.error());
        }
        if (auto ex = db.execute(step.sql); ex.isErr()) {
            txn.rollback();
            return Result<int>::err(ex.error());
        }
        auto rec =
            db.prepare("INSERT INTO schema_migrations(version, name, checksum, applied_at_ms) "
                       "VALUES(?1, ?2, ?3, ?4);");
        if (rec.isErr()) {
            txn.rollback();
            return Result<int>::err(rec.error());
        }
        const auto nowMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::system_clock::now().time_since_epoch())
                               .count();
        if (auto b1 = rec.value().bindInt64(1, step.version); b1.isErr()) {
            txn.rollback();
            return Result<int>::err(b1.error());
        }
        if (auto b2 = rec.value().bindText(2, step.name); b2.isErr()) {
            txn.rollback();
            return Result<int>::err(b2.error());
        }
        if (auto b3 = rec.value().bindText(3, computeChecksum(step.sql)); b3.isErr()) {
            txn.rollback();
            return Result<int>::err(b3.error());
        }
        if (auto b4 = rec.value().bindInt64(4, nowMs); b4.isErr()) {
            txn.rollback();
            return Result<int>::err(b4.error());
        }
        if (auto st = rec.value().step(); st.isErr()) {
            txn.rollback();
            return Result<int>::err(st.error());
        }
        if (auto uv = db.execute("PRAGMA user_version = " + std::to_string(step.version) + ";");
            uv.isErr()) {
            txn.rollback();
            return Result<int>::err(uv.error());
        }
        if (auto cm = txn.commit(); cm.isErr()) {
            txn.rollback();
            return Result<int>::err(cm.error());
        }
        ++appliedCount;
    }

    return Result<int>::ok(appliedCount);
}

} // namespace aurora::persistence
