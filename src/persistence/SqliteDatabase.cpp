#include "aurora/persistence/SqliteDatabase.hpp"

#include <cassert>
#include <chrono>
#include <sqlite3.h>
#include <system_error>
#include <utility>

namespace aurora::persistence {
namespace {

using aurora::domain::errors::Error;
using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::Result;

Error makeSqliteError(std::string_view context, sqlite3* db) {
    const char* msg = (db != nullptr) ? sqlite3_errmsg(db) : "unknown sqlite error";
    return Error{ErrorCode::PersistenceQueryFailed, std::string(context) + ": " + msg};
}

std::string pathToUtf8(const std::filesystem::path& p) {
    const std::u8string u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

} // namespace

SqliteStatement::SqliteStatement(sqlite3* db, sqlite3_stmt* stmt) : db_(db), stmt_(stmt) {}

SqliteStatement::~SqliteStatement() {
    if (stmt_ != nullptr) {
        sqlite3_finalize(stmt_);
        stmt_ = nullptr;
    }
}

SqliteStatement::SqliteStatement(SqliteStatement&& other) noexcept
    : db_(other.db_), stmt_(other.stmt_) {
    other.db_ = nullptr;
    other.stmt_ = nullptr;
}

SqliteStatement& SqliteStatement::operator=(SqliteStatement&& other) noexcept {
    if (this != &other) {
        if (stmt_ != nullptr) {
            sqlite3_finalize(stmt_);
        }
        db_ = other.db_;
        stmt_ = other.stmt_;
        other.db_ = nullptr;
        other.stmt_ = nullptr;
    }
    return *this;
}

Result<void> SqliteStatement::bindNull(int index) {
    if (sqlite3_bind_null(stmt_, index) != SQLITE_OK) {
        return Result<void>::err(makeSqliteError("bindNull", db_));
    }
    return Result<void>::ok();
}

Result<void> SqliteStatement::bindInt64(int index, std::int64_t value) {
    if (sqlite3_bind_int64(stmt_, index, value) != SQLITE_OK) {
        return Result<void>::err(makeSqliteError("bindInt64", db_));
    }
    return Result<void>::ok();
}

Result<void> SqliteStatement::bindDouble(int index, double value) {
    if (sqlite3_bind_double(stmt_, index, value) != SQLITE_OK) {
        return Result<void>::err(makeSqliteError("bindDouble", db_));
    }
    return Result<void>::ok();
}

Result<void> SqliteStatement::bindText(int index, std::string_view value) {
    if (sqlite3_bind_text(stmt_, index, value.data(), static_cast<int>(value.size()),
                          SQLITE_TRANSIENT) != SQLITE_OK) {
        return Result<void>::err(makeSqliteError("bindText", db_));
    }
    return Result<void>::ok();
}

Result<void> SqliteStatement::bindBlob(int index, const std::vector<std::uint8_t>& data) {
    if (sqlite3_bind_blob(stmt_, index,
                          data.empty() ? static_cast<const void*>("")
                                       : static_cast<const void*>(data.data()),
                          static_cast<int>(data.size()), SQLITE_TRANSIENT) != SQLITE_OK) {
        return Result<void>::err(makeSqliteError("bindBlob", db_));
    }
    return Result<void>::ok();
}

Result<bool> SqliteStatement::step() {
    const int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) {
        return Result<bool>::ok(true);
    }
    if (rc == SQLITE_DONE) {
        return Result<bool>::ok(false);
    }
    return Result<bool>::err(makeSqliteError("step", db_));
}

Result<void> SqliteStatement::reset() {
    if (sqlite3_reset(stmt_) != SQLITE_OK) {
        return Result<void>::err(makeSqliteError("reset", db_));
    }
    sqlite3_clear_bindings(stmt_);
    return Result<void>::ok();
}

bool SqliteStatement::isNull(int col) const noexcept {
    return sqlite3_column_type(stmt_, col) == SQLITE_NULL;
}

std::int64_t SqliteStatement::columnInt64(int col) const noexcept {
    return sqlite3_column_int64(stmt_, col);
}

double SqliteStatement::columnDouble(int col) const noexcept {
    return sqlite3_column_double(stmt_, col);
}

std::string SqliteStatement::columnText(int col) const {
    const unsigned char* txt = sqlite3_column_text(stmt_, col);
    if (txt == nullptr) {
        return {};
    }
    const int bytes = sqlite3_column_bytes(stmt_, col);
    return std::string(reinterpret_cast<const char*>(txt), static_cast<std::size_t>(bytes));
}

std::vector<std::uint8_t> SqliteStatement::columnBlob(int col) const {
    const void* ptr = sqlite3_column_blob(stmt_, col);
    const int bytes = sqlite3_column_bytes(stmt_, col);
    if (ptr == nullptr || bytes <= 0) {
        return {};
    }
    const auto* raw = static_cast<const std::uint8_t*>(ptr);
    return std::vector<std::uint8_t>(raw, raw + bytes);
}

int SqliteStatement::columnCount() const noexcept {
    return sqlite3_column_count(stmt_);
}

SqliteDatabase::SqliteDatabase(sqlite3* db, std::thread::id ownerThread)
    : db_(db), ownerThread_(ownerThread) {}

SqliteDatabase::~SqliteDatabase() {
    close();
}

SqliteDatabase::SqliteDatabase(SqliteDatabase&& other) noexcept
    : db_(other.db_), ownerThread_(other.ownerThread_) {
    other.db_ = nullptr;
}

SqliteDatabase& SqliteDatabase::operator=(SqliteDatabase&& other) noexcept {
    if (this != &other) {
        close();
        db_ = other.db_;
        ownerThread_ = other.ownerThread_;
        other.db_ = nullptr;
    }
    return *this;
}

void SqliteDatabase::assertOwnerThread() const noexcept {
    assert(db_ == nullptr || std::this_thread::get_id() == ownerThread_);
}

std::string SqliteDatabase::sqliteVersion() noexcept {
    return sqlite3_libversion();
}

Result<SqliteDatabase> SqliteDatabase::open(const std::filesystem::path& path,
                                            const SqliteConfig& config) {
    if (config.mode == SqliteOpenMode::ReadWriteCreate && path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
    }

    const int flags = (config.mode == SqliteOpenMode::ReadOnly)
                          ? (SQLITE_OPEN_READONLY | SQLITE_OPEN_NOMUTEX)
                          : (SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX);

    sqlite3* raw = nullptr;
    const std::string utf8Path = pathToUtf8(path);
    const int rc = sqlite3_open_v2(utf8Path.c_str(), &raw, flags, nullptr);
    if (rc != SQLITE_OK) {
        const Error err = makeSqliteError("sqlite3_open_v2", raw);
        if (raw != nullptr) {
            sqlite3_close_v2(raw);
        }
        return Result<SqliteDatabase>::err(err);
    }

    SqliteDatabase db(raw, std::this_thread::get_id());
    if (auto pragmasRes = db.applyPragmas(config, false); pragmasRes.isErr()) {
        return Result<SqliteDatabase>::err(pragmasRes.error());
    }
    return Result<SqliteDatabase>::ok(std::move(db));
}

Result<SqliteDatabase> SqliteDatabase::openInMemory(const SqliteConfig& config) {
    sqlite3* raw = nullptr;
    const int rc =
        sqlite3_open_v2(":memory:", &raw,
                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX, nullptr);
    if (rc != SQLITE_OK) {
        const Error err = makeSqliteError("sqlite3_open_v2(:memory:)", raw);
        if (raw != nullptr) {
            sqlite3_close_v2(raw);
        }
        return Result<SqliteDatabase>::err(err);
    }
    SqliteDatabase db(raw, std::this_thread::get_id());
    if (auto pragmasRes = db.applyPragmas(config, true); pragmasRes.isErr()) {
        return Result<SqliteDatabase>::err(pragmasRes.error());
    }
    return Result<SqliteDatabase>::ok(std::move(db));
}

Result<SqliteDatabase> SqliteDatabase::openWithIntegrityRecovery(const std::filesystem::path& path,
                                                                 const SqliteConfig& config,
                                                                 bool* outRecoveredFromCorruption) {
    if (outRecoveredFromCorruption != nullptr) {
        *outRecoveredFromCorruption = false;
    }

    auto opened = open(path, config);
    if (opened.isOk() && opened.value().checkIntegrityBounded(10)) {
        return opened;
    }

    if (opened.isOk()) {
        opened.value().close();
    }

    // Quarantine corrupt database + WAL/SHM sidecars before rebuilding.
    const auto ts = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now().time_since_epoch())
                        .count();
    std::error_code ec;
    if (std::filesystem::exists(path, ec)) {
        const std::filesystem::path quarantinePath =
            path.string() + ".corrupt." + std::to_string(ts);
        std::filesystem::rename(path, quarantinePath, ec);
        std::filesystem::remove(path.string() + "-wal", ec);
        std::filesystem::remove(path.string() + "-shm", ec);
    }

    if (outRecoveredFromCorruption != nullptr) {
        *outRecoveredFromCorruption = true;
    }
    return open(path, config);
}

Result<void> SqliteDatabase::backupToFile(const SqliteDatabase& source,
                                          const std::filesystem::path& destPath) {
    source.assertOwnerThread();
    auto destRes =
        open(destPath, SqliteConfig{SqliteOpenMode::ReadWriteCreate, 5000, false, false});
    if (destRes.isErr()) {
        return Result<void>::err(destRes.error());
    }
    sqlite3_backup* backup = sqlite3_backup_init(destRes.value().db_, "main", source.db_, "main");
    if (backup == nullptr) {
        return Result<void>::err(makeSqliteError("sqlite3_backup_init", destRes.value().db_));
    }
    const int stepRc = sqlite3_backup_step(backup, -1);
    const int finishRc = sqlite3_backup_finish(backup);
    if (stepRc != SQLITE_DONE || finishRc != SQLITE_OK) {
        return Result<void>::err(makeSqliteError("sqlite3_backup", destRes.value().db_));
    }
    return Result<void>::ok();
}

Result<void> SqliteDatabase::applyPragmas(const SqliteConfig& config, bool isMemory) {
    sqlite3_busy_timeout(db_, config.busyTimeoutMs);
    if (config.enableForeignKeys) {
        if (auto res = execute("PRAGMA foreign_keys = ON;"); res.isErr()) {
            return res;
        }
    }
    if (config.mode != SqliteOpenMode::ReadOnly) {
        if (config.enableWal && !isMemory) {
            if (auto res = execute("PRAGMA journal_mode = WAL;"); res.isErr()) {
                return res;
            }
            if (auto res = execute("PRAGMA synchronous = NORMAL;"); res.isErr()) {
                return res;
            }
        }
        if (auto res = execute("PRAGMA temp_store = MEMORY;"); res.isErr()) {
            return res;
        }
    }
    return Result<void>::ok();
}

Result<void> SqliteDatabase::execute(std::string_view sql) {
    assertOwnerThread();
    std::string sqlStr(sql);
    char* errMsg = nullptr;
    const int rc = sqlite3_exec(db_, sqlStr.c_str(), nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        Error err{ErrorCode::PersistenceQueryFailed,
                  errMsg != nullptr ? errMsg : sqlite3_errmsg(db_)};
        if (errMsg != nullptr) {
            sqlite3_free(errMsg);
        }
        return Result<void>::err(err);
    }
    return Result<void>::ok();
}

Result<SqliteStatement> SqliteDatabase::prepare(std::string_view sql) const {
    assertOwnerThread();
    sqlite3_stmt* stmt = nullptr;
    const int rc =
        sqlite3_prepare_v2(db_, sql.data(), static_cast<int>(sql.size()), &stmt, nullptr);
    if (rc != SQLITE_OK) {
        return Result<SqliteStatement>::err(makeSqliteError("sqlite3_prepare_v2", db_));
    }
    return Result<SqliteStatement>::ok(SqliteStatement(db_, stmt));
}

bool SqliteDatabase::checkIntegrityBounded(int maxErrors) {
    assertOwnerThread();
    auto stmtRes = prepare("PRAGMA integrity_check(" + std::to_string(maxErrors) + ");");
    if (stmtRes.isErr()) {
        return false;
    }
    auto stepRes = stmtRes.value().step();
    if (stepRes.isErr() || !stepRes.value()) {
        return false;
    }
    return stmtRes.value().columnText(0) == "ok";
}

std::int64_t SqliteDatabase::lastInsertRowId() const noexcept {
    assertOwnerThread();
    return sqlite3_last_insert_rowid(db_);
}

int SqliteDatabase::changes() const noexcept {
    assertOwnerThread();
    return sqlite3_changes(db_);
}

void SqliteDatabase::close() noexcept {
    if (db_ != nullptr) {
        assertOwnerThread();
        sqlite3_close_v2(db_);
        db_ = nullptr;
    }
}

SqliteTransaction::SqliteTransaction(SqliteDatabase& db, bool immediate)
    : db_(db), immediate_(immediate) {}

SqliteTransaction::~SqliteTransaction() {
    if (active_ && !committed_) {
        rollback();
    }
}

Result<void> SqliteTransaction::begin() {
    if (active_) {
        return Result<void>::ok();
    }
    auto res = db_.execute(immediate_ ? "BEGIN IMMEDIATE;" : "BEGIN;");
    if (res.isOk()) {
        active_ = true;
    }
    return res;
}

Result<void> SqliteTransaction::commit() {
    if (!active_ || committed_) {
        return Result<void>::ok();
    }
    auto res = db_.execute("COMMIT;");
    if (res.isOk()) {
        committed_ = true;
        active_ = false;
    }
    return res;
}

void SqliteTransaction::rollback() noexcept {
    if (active_ && !committed_) {
        (void)db_.execute("ROLLBACK;");
        active_ = false;
    }
}

} // namespace aurora::persistence
