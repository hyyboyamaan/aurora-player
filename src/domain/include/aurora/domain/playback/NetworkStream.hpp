#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace aurora::domain::playback {

enum class NetworkStreamErrorKind : std::uint8_t {
    None = 0,
    DnsFailure = 1,
    TlsFailure = 2,
    HttpClientError = 3,
    HttpServerError = 4,
    StalledTimeout = 5,
    MidStreamDisconnect = 6,
};

struct NetworkUrl {
    std::string scheme; // "http" or "https"
    std::string host;
    std::optional<std::uint16_t> port;
    std::string pathAndQuery;
    std::string rawNormalized;

    [[nodiscard]] static errors::Result<NetworkUrl> parse(std::string_view rawUrl);

    /// Host-only redacted representation (never includes query strings, tokens, or credentials).
    [[nodiscard]] std::string redactedHostOnly() const;

    bool operator==(const NetworkUrl&) const = default;
};

struct NetworkOptionsConfig {
    int timeoutSeconds{10};
    int maxRedirects{5};
    bool tlsVerify{true};
    bool allowYtdlHooks{false};
    std::string userAgent{"AuroraPlayer/0.1"};
};

class NetworkStreamPolicy {
  public:
    void setAlwaysAllowHttps(bool allow) noexcept {
        alwaysAllowHttps_ = allow;
    }
    [[nodiscard]] bool alwaysAllowHttps() const noexcept {
        return alwaysAllowHttps_;
    }

    [[nodiscard]] bool requiresConfirmation(const NetworkUrl& url) const;
    void confirmHostForSession(std::string_view host);
    void clearSessionConfirmations() noexcept;

    [[nodiscard]] static std::vector<std::pair<std::string, std::string>>
    mpvNetworkOptions(const NetworkOptionsConfig& cfg = {});

    [[nodiscard]] static NetworkStreamErrorKind classifyHttpStatus(int statusCode) noexcept;

  private:
    bool alwaysAllowHttps_{false};
    std::set<std::string, std::less<>> confirmedHosts_;
};

} // namespace aurora::domain::playback
