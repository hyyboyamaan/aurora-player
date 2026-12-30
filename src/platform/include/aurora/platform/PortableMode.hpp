#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace aurora::platform {

struct PortablePaths final {
    bool isPortable{false};
    std::filesystem::path dataRoot;
    std::filesystem::path settingsFile;
    std::filesystem::path databaseFile;
    std::filesystem::path cacheDir;
    std::filesystem::path logDir;
    std::filesystem::path themesDir;
};

class PortableModeResolver final {
  public:
    [[nodiscard]] static bool isPortableMode(const std::filesystem::path& executableDir,
                                             bool cliPortableFlag);

    [[nodiscard]] static domain::errors::Result<PortablePaths>
    resolvePaths(const std::filesystem::path& executableDir,
                 const std::filesystem::path& userProfileDir, bool cliPortableFlag,
                 bool writableCheckOverride = true);

    [[nodiscard]] static bool allowsSystemRegistrations(bool isPortable) noexcept {
        return !isPortable;
    }

    [[nodiscard]] static std::filesystem::path
    resolveRemovableMedia(const std::filesystem::path& currentRootMount,
                          std::string_view relativePath);
};

} // namespace aurora::platform
