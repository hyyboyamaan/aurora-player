#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace aurora::platform {

struct SafDocumentMetadata {
    std::string uri;
    std::string displayName;
    std::string mimeType;
    std::int64_t sizeBytes{-1};
    bool isCloudBacked{false};
};

enum class SafUriStatus : std::uint8_t {
    Valid = 0,
    InvalidScheme = 1,
    Empty = 2,
    PermissionRevoked = 3,
    ProviderTimeout = 4
};

struct SafResolutionResult {
    SafUriStatus status{SafUriStatus::Empty};
    bool shouldPersistPermission{false};
    bool promptRepick{false};
    std::optional<SafDocumentMetadata> metadata;
    std::string userMessage;
};

class SafUriValidator {
  public:
    static constexpr std::chrono::milliseconds kDefaultCloudTimeout{5000};

    [[nodiscard]] static bool isContentUri(std::string_view uri) noexcept;

    [[nodiscard]] static SafResolutionResult
    validateAndResolve(std::string_view uri, bool historyEnabled, bool permissionGranted,
                       bool providerTimedOut = false,
                       const std::optional<SafDocumentMetadata>& resolvedMeta = std::nullopt);
};

} // namespace aurora::platform
