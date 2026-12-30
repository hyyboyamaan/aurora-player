#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

struct sqlite3;
struct sqlite3_stmt;

namespace aurora::persistence {

enum class SqliteOpenMode : std::uint8_t {
    ReadWriteCreate = 0,
    ReadOnly = 1,
};

struct SqliteConfig {
    SqliteOpenMode mode{SqliteOpenMode::ReadWriteCreate};
    int busyTimeoutMs{5000};
    bool enableWal{true};
    bool enableForeignKeys{true};
};

class SqliteStatement {
  public:
    SqliteStatement() = default;
    SqliteStatement(sqlite3* db, sqlite3_stmt* stmt);
    ~SqliteStatement();

    SqliteStatement(const SqliteStatement&) = delete;
    SqliteStatement& operator=(const SqliteStatement&) = delete;
    SqliteStatement(SqliteStatement&& other) noexcept;
    SqliteStatement& operator=(SqliteStatement&& other) noexcept;

    domain::errors::Result<void> bindNull(int index);
    domain::errors::Result<void> bindInt64(int index, std::int64_t value);
    domain::errors::Result<void> bindDouble(int index, double value);
    domain::errors::Result<void> bindText(int index, std::string_view value);
    domain::errors::Result<void> bindBlob(int index, const std::vector<std::uint8_t>& data);

    [[nodiscard]] domain::errors::Result<bool> step();
    domain::errors::Result<void> reset();

    [[nodiscard]] bool isNull(int col) const noexcept;
    [[nodiscard]] std::int64_t columnInt64(int col) const noexcept;
    [[nodiscard]] double columnDouble(int col) const noexcept;
    [[nodiscard]] std::string columnText(int col) const;
    [[nodiscard]] std::vector<std::uint8_t> columnBlob(int col) const;
    [[nodiscard]] int columnCount() const noexcept;

  private:
    sqlite3* db_{nullptr};
    sqlite3_stmt* stmt_{nullptr};
};

/// Thread-confined RAII wrapper around sqlite3*.
/// Connections must never be shared across threads; use one writer connection
/// and dedicated read-only connections on reader threads.
class SqliteDatabase {
  public:
    SqliteDatabase() = default;
    ~SqliteDatabase();

    SqliteDatabase(const SqliteDatabase&) = delete;
    SqliteDatabase& operator=(const SqliteDatabase&) = delete;
    SqliteDatabase(SqliteDatabase&& other) noexcept;
    SqliteDatabase& operator=(SqliteDatabase&& other) noexcept;

    [[nodiscard]] static domain::errors::Result<SqliteDatabase>
    open(const std::filesystem::path& path, const SqliteConfig& config = {});

    [[nodiscard]] static domain::errors::Result<SqliteDatabase>
    openInMemory(const SqliteConfig& config = {});

    /// Opens a file-backed database, checks bounded integrity, and quarantines +
    /// rebuilds if corrupt.
    [[nodiscard]] static domain::errors::Result<SqliteDatabase>
    openWithIntegrityRecovery(const std::filesystem::path& path, const SqliteConfig& config = {},
                              bool* outRecoveredFromCorruption = nullptr);

    static domain::errors::Result<void> backupToFile(const SqliteDatabase& source,
                                                     const std::filesystem::path& destPath);

    [[nodiscard]] static std::string sqliteVersion() noexcept;

    domain::errors::Result<void> execute(std::string_view sql);
    [[nodiscard]] domain::errors::Result<SqliteStatement> prepare(std::string_view sql) const;

    [[nodiscard]] bool checkIntegrityBounded(int maxErrors = 10);
    [[nodiscard]] std::int64_t lastInsertRowId() const noexcept;
    [[nodiscard]] int changes() const noexcept;
    [[nodiscard]] bool isOpen() const noexcept {
        return db_ != nullptr;
    }

    void close() noexcept;

  private:
    SqliteDatabase(sqlite3* db, std::thread::id ownerThread);
    domain::errors::Result<void> applyPragmas(const SqliteConfig& config, bool isMemory);
    void assertOwnerThread() const noexcept;

    sqlite3* db_{nullptr};
    std::thread::id ownerThread_;
};

class SqliteTransaction {
  public:
    explicit SqliteTransaction(SqliteDatabase& db, bool immediate = true);
    ~SqliteTransaction();

    SqliteTransaction(const SqliteTransaction&) = delete;
    SqliteTransaction& operator=(const SqliteTransaction&) = delete;

    [[nodiscard]] domain::errors::Result<void> begin();
    [[nodiscard]] domain::errors::Result<void> commit();
    void rollback() noexcept;

  private:
    SqliteDatabase& db_;
    bool immediate_{true};
    bool active_{false};
    bool committed_{false};
};

} // namespace aurora::persistence
