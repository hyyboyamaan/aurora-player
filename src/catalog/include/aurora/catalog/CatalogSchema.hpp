#pragma once

#include "aurora/persistence/MigrationRunner.hpp"

#include <vector>

namespace aurora::catalog {

[[nodiscard]] std::vector<aurora::persistence::MigrationStep> catalogSchemaMigrations();

} // namespace aurora::catalog
