#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <compare>
#include <cstdint>
#include <string>
#include <string_view>

namespace aurora::app {

struct AppSemVer final {
    std::uint32_t major{0};
    std::uint32_t minor{0};
    std::uint32_t patch{0};

    [[nodiscard]] std::string toString() const;
    [[nodiscard]] auto operator<=>(const AppSemVer&) const = default;
};

struct UpdateMetadata final {
    AppSemVer version;
    std::uint64_t expiresAtUnixSec{0};
    std::string downloadUrl;
    std::string artifactSha256;
    std::string signatureHex;
};

class UpdateCheckPolicy final {
  public:
    [[nodiscard]] bool isEnabled() const noexcept {
        return enabled_;
    }
    void setEnabled(bool enabled) noexcept {
        enabled_ = enabled;
    }

    [[nodiscard]] static constexpr std::string_view metadataEndpoint() noexcept {
        return "https://updates.aurora-player.org/v1/latest.json";
    }

  private:
    bool enabled_{false};
};

class UpdateMetadataVerifier final {
  public:
    explicit UpdateMetadataVerifier(std::string pinnedPublicKeyHex);

    [[nodiscard]] domain::errors::Result<bool>
    verifyAndCheckAvailable(const UpdateMetadata& metadata, const AppSemVer& currentVersion,
                            std::uint64_t nowUnixSec) const;

    [[nodiscard]] static std::string canonicalPayload(const UpdateMetadata& metadata);
    [[nodiscard]] static std::string computeSignatureHex(const UpdateMetadata& metadata,
                                                         std::string_view publicKeyHex);

  private:
    std::string pinnedPublicKeyHex_;
};

} // namespace aurora::app
