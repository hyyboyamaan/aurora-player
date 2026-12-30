#include "aurora/catalog/NetworkLocations.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <cctype>

namespace aurora::catalog {

using namespace aurora::domain::errors;

namespace {

bool hasUnsafePathSegment(std::string_view rel) noexcept {
    if (rel.empty() || rel.find('\0') != std::string_view::npos) {
        return true;
    }
    for (char ch : rel) {
        if (static_cast<unsigned char>(ch) < 0x20) {
            return true;
        }
    }
    std::size_t pos = 0;
    while (pos <= rel.size()) {
        const auto slash = rel.find_first_of("/\\", pos);
        const auto seg =
            (slash == std::string_view::npos) ? rel.substr(pos) : rel.substr(pos, slash - pos);
        if (seg == "..") {
            return true;
        }
        if (slash == std::string_view::npos) {
            break;
        }
        pos = slash + 1;
    }
    return false;
}

std::string toLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

} // namespace

Result<void> NetworkLocationsManager::addLocation(const NetworkLocation& loc,
                                                  const std::optional<SensitiveString>& password,
                                                  const StoreSecretFn& storeSecret) {
    if (!networkLocationsEnabled_) {
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.network.locations_disabled",
                                           "Network locations are disabled", false));
    }
    if (loc.id.empty() || loc.baseUrlOrPath.empty()) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.network.invalid_location",
                                           "Location id and URL/path are required", false));
    }
    if (loc.baseUrlOrPath.find('@') != std::string::npos) {
        return Result<void>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.network.disallowed_credentials",
                      "Embedded credentials in network location URL are forbidden", false));
    }
    if (loc.kind == NetworkLocationKind::WebDavHttps) {
        const auto lower = toLowerAscii(loc.baseUrlOrPath);
        if (lower.rfind("https://", 0) != 0) {
            return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                               "error.network.tls_required",
                                               "WebDAV network locations require https://", false));
        }
    }
    if (!loc.anonymous && password.has_value()) {
        if (!storeSecret) {
            return Result<void>::err(makeError(ErrorCode::PlatformUnavailable,
                                               "error.credentials.unavailable",
                                               "Credential store callback missing", false));
        }
        if (auto r = storeSecret("netloc:" + loc.id, *password); r.isErr()) {
            return r;
        }
    }
    locations_.push_back(loc);
    return Result<void>::ok();
}

Result<void> NetworkLocationsManager::verifyTofuCertificate(std::string_view locationId,
                                                            std::string_view sha256) const {
    for (const auto& loc : locations_) {
        if (loc.id == locationId) {
            if (!loc.trustedCertSha256.has_value() || *loc.trustedCertSha256 != sha256) {
                return Result<void>::err(
                    makeError(ErrorCode::PlatformPermissionDenied, "error.network.tls_mismatch",
                              "Server certificate does not match TOFU pin", false));
            }
            return Result<void>::ok();
        }
    }
    return Result<void>::err(makeError(ErrorCode::FileNotFound, "error.network.not_found",
                                       "Network location not found", false));
}

Result<std::vector<NetworkDirectoryEntry>> NetworkLocationsManager::validateDirectoryListing(
    const std::vector<NetworkDirectoryEntry>& rawEntries) const {
    if (!networkLocationsEnabled_) {
        return Result<std::vector<NetworkDirectoryEntry>>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.network.locations_disabled",
                      "Network locations are disabled", false));
    }
    if (rawEntries.size() > kMaxDirectoryEntries) {
        return Result<std::vector<NetworkDirectoryEntry>>::err(
            makeError(ErrorCode::FileReadFailed, "error.network.listing_too_large",
                      "Network directory listing exceeds 5000-entry cap", false));
    }
    std::vector<NetworkDirectoryEntry> clean;
    clean.reserve(rawEntries.size());
    for (const auto& e : rawEntries) {
        if (e.isSymlink || hasUnsafePathSegment(e.relativePath)) {
            continue;
        }
        clean.push_back(e);
    }
    return Result<std::vector<NetworkDirectoryEntry>>::ok(std::move(clean));
}

} // namespace aurora::catalog
