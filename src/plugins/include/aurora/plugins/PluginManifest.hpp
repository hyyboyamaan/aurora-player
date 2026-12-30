#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace aurora::plugins {

inline constexpr std::uint32_t kSupportedPluginApiVersion = 1;
inline constexpr std::size_t kMaxManifestBytes = 65536;
inline constexpr std::size_t kMaxPackageFiles = 256;
inline constexpr std::uint64_t kMaxPackageUncompressedBytes = 16ULL * 1024ULL * 1024ULL;
inline constexpr std::uint64_t kMaxPackageCompressionRatio = 20ULL;

struct SemVer final {
    std::uint32_t major{0};
    std::uint32_t minor{0};
    std::uint32_t patch{0};

    [[nodiscard]] static domain::errors::Result<SemVer> parse(std::string_view text);
    [[nodiscard]] std::string toString() const;
    [[nodiscard]] auto operator<=>(const SemVer&) const = default;
};

struct PluginManifest final {
    std::string id;
    std::string name;
    SemVer version;
    std::string author;
    std::uint32_t apiVersion{0};
    SemVer minAppVersion;
    std::vector<std::string> requestedCapabilities;
    std::string entryPoint;
    std::string contentSha256;
};

struct PluginSignature final {
    std::string publisherId;
    std::string algorithm;
    std::string signatureHex;
};

struct PackageEntry final {
    std::string path;
    std::uint64_t uncompressedSize{0};
    std::uint64_t compressedSize{0};
    bool isSymlink{false};
};

class TrustedPublisherStore final {
  public:
    void addPublisher(std::string publisherId, std::string publicKeyHex);
    void revokePublisher(std::string_view publisherId);
    [[nodiscard]] bool isTrusted(std::string_view publisherId) const;
    [[nodiscard]] std::string publicKeyHex(std::string_view publisherId) const;

  private:
    struct PublisherRecord final {
        std::string publicKeyHex;
        bool revoked{false};
    };

    std::unordered_map<std::string, PublisherRecord> publishers_;
};

class IPluginSignatureVerifier {
  public:
    virtual ~IPluginSignatureVerifier() = default;

    [[nodiscard]] virtual domain::errors::Result<void>
    verify(const PluginManifest& manifest, const PluginSignature& signature,
           const TrustedPublisherStore& store) const = 0;
};

class CanonicalPluginSignatureVerifier final : public IPluginSignatureVerifier {
  public:
    [[nodiscard]] domain::errors::Result<void>
    verify(const PluginManifest& manifest, const PluginSignature& signature,
           const TrustedPublisherStore& store) const override;

    [[nodiscard]] static std::string computeSignatureHex(const PluginManifest& manifest,
                                                         std::string_view publisherPublicKeyHex);
};

[[nodiscard]] bool isKnownCapability(std::string_view capability);
[[nodiscard]] std::vector<std::string_view> knownCapabilities();

[[nodiscard]] std::string sha256Hex(std::string_view data);
[[nodiscard]] std::string canonicalManifestPayload(const PluginManifest& manifest);

[[nodiscard]] domain::errors::Result<PluginManifest>
parsePluginManifest(std::string_view jsonText, std::size_t maxBytes = kMaxManifestBytes);

[[nodiscard]] domain::errors::Result<void> validatePluginManifest(const PluginManifest& manifest,
                                                                  const SemVer& currentAppVersion);

[[nodiscard]] domain::errors::Result<void>
checkDuplicatePluginId(const std::vector<PluginManifest>& installed,
                       const PluginManifest& candidate);

[[nodiscard]] domain::errors::Result<void> checkUpgradeAllowed(const PluginManifest& installed,
                                                               const PluginManifest& candidate);

[[nodiscard]] domain::errors::Result<void> verifyContentHash(const PluginManifest& manifest,
                                                             std::string_view contentBytes);

[[nodiscard]] domain::errors::Result<void>
validatePackageEntries(const std::vector<PackageEntry>& entries);

} // namespace aurora::plugins
