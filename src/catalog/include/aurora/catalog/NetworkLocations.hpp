#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/errors/SensitiveString.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::catalog {

enum class NetworkLocationKind : std::uint8_t {
    WebDavHttps = 0,
    OsMountedShare = 1,
};

struct NetworkLocation {
    std::string id;
    NetworkLocationKind kind{NetworkLocationKind::WebDavHttps};
    std::string baseUrlOrPath;
    std::string displayName;
    std::optional<std::string> trustedCertSha256;
    bool anonymous{true};
};

struct NetworkDirectoryEntry {
    std::string name;
    std::string relativePath;
    bool isDirectory{false};
    bool isSymlink{false};
    std::int64_t sizeBytes{0};
};

class NetworkLocationsManager {
  public:
    static constexpr std::size_t kMaxDirectoryEntries = 5000;
    static constexpr std::size_t kMaxPropfindXmlBytes = 2u * 1024u * 1024u;

    using StoreSecretFn = std::function<domain::errors::Result<void>(
        std::string_view key, const domain::errors::SensitiveString& secret)>;

    void setNetworkLocationsEnabled(bool enabled) noexcept {
        networkLocationsEnabled_ = enabled;
    }
    [[nodiscard]] bool networkLocationsEnabled() const noexcept {
        return networkLocationsEnabled_;
    }

    void setScanNetworkLocationsEnabled(bool enabled) noexcept {
        scanNetworkLocationsEnabled_ = enabled;
    }
    [[nodiscard]] bool scanNetworkLocationsEnabled() const noexcept {
        return scanNetworkLocationsEnabled_;
    }

    [[nodiscard]] domain::errors::Result<void>
    addLocation(const NetworkLocation& loc,
                const std::optional<domain::errors::SensitiveString>& password,
                const StoreSecretFn& storeSecret);

    [[nodiscard]] domain::errors::Result<void>
    verifyTofuCertificate(std::string_view locationId, std::string_view sha256Fingerprint) const;

    [[nodiscard]] domain::errors::Result<std::vector<NetworkDirectoryEntry>>
    validateDirectoryListing(const std::vector<NetworkDirectoryEntry>& rawEntries) const;

    [[nodiscard]] const std::vector<NetworkLocation>& locations() const noexcept {
        return locations_;
    }

  private:
    bool networkLocationsEnabled_{false};
    bool scanNetworkLocationsEnabled_{false};
    std::vector<NetworkLocation> locations_;
};

} // namespace aurora::catalog
