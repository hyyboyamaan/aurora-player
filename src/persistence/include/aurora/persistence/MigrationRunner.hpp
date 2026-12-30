#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/persistence/SqliteDatabase.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace aurora::persistence {

struct MigrationStep {
    std::int64_t version{0};
    std::string name;
    std::string sql;
};

class MigrationRunner {
  public:
    [[nodiscard]] static std::string computeChecksum(std::string_view sql);

    [[nodiscard]] static domain::errors::Result<std::int64_t>
    currentVersion(const SqliteDatabase& db);

    [[nodiscard]] static domain::errors::Result<int>
    migrateUp(SqliteDatabase& db, const std::vector<MigrationStep>& steps,
              const std::optional<std::filesystem::path>& backupBeforeMigratePath = std::nullopt);
};

} // namespace aurora::persistence
