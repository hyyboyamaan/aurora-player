#include "aurora/platform/PortableMode.hpp"

#include "aurora/domain/errors/Error.hpp"

namespace aurora::platform {

namespace {

using domain::errors::ErrorCode;
using domain::errors::makeError;
using domain::errors::Result;

} // namespace

bool PortableModeResolver::isPortableMode(const std::filesystem::path& executableDir,
                                          bool cliPortableFlag) {
    if (cliPortableFlag) {
        return true;
    }
    std::error_code ec;
    return std::filesystem::exists(executableDir / "portable.marker", ec);
}

Result<PortablePaths>
PortableModeResolver::resolvePaths(const std::filesystem::path& executableDir,
                                   const std::filesystem::path& userProfileDir,
                                   bool cliPortableFlag, bool writableCheckOverride) {
    const bool portable = isPortableMode(executableDir, cliPortableFlag);
    const std::filesystem::path root = portable ? (executableDir / "data") : userProfileDir;

    if (portable && !writableCheckOverride) {
        return Result<PortablePaths>::err(makeError(
            ErrorCode::PlatformPermissionDenied, "error.platform.portable_readonly",
            "Portable data directory is read-only; refusing silent fallback to user profile",
            false));
    }

    PortablePaths out;
    out.isPortable = portable;
    out.dataRoot = root;
    out.settingsFile = root / "settings.json";
    out.databaseFile = root / "aurora.db";
    out.cacheDir = root / "cache";
    out.logDir = root / "logs";
    out.themesDir = root / "themes";
    return Result<PortablePaths>::ok(out);
}

std::filesystem::path
PortableModeResolver::resolveRemovableMedia(const std::filesystem::path& currentRootMount,
                                            std::string_view relativePath) {
    return currentRootMount / std::filesystem::path(relativePath);
}

} // namespace aurora::platform
