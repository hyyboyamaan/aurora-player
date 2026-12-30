#include "aurora/domain/playback/NetworkStream.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>

namespace aurora::domain::playback {

using aurora::domain::errors::ErrorCode;
using aurora::domain::errors::makeError;
using aurora::domain::errors::Result;

namespace {

std::string toLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

bool hasControlOrWhitespace(std::string_view s) noexcept {
    for (char rawCh : s) {
        const auto ch = static_cast<unsigned char>(rawCh);
        if (ch <= 0x20 || ch == 0x7F) {
            return true;
        }
    }
    return false;
}

} // namespace

Result<NetworkUrl> NetworkUrl::parse(std::string_view rawUrl) {
    if (rawUrl.empty() || hasControlOrWhitespace(rawUrl)) {
        return Result<NetworkUrl>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.network.invalid_url",
                      "URL is empty or contains whitespace/control chars", false));
    }

    const auto schemeSep = rawUrl.find("://");
    if (schemeSep == std::string_view::npos) {
        return Result<NetworkUrl>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                 "error.network.invalid_scheme",
                                                 "URL missing :// scheme separator", false));
    }

    const std::string scheme = toLowerAscii(rawUrl.substr(0, schemeSep));
    if (scheme != "http" && scheme != "https") {
        return Result<NetworkUrl>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                 "error.network.disallowed_scheme",
                                                 "Only http and https schemes are allowed", false));
    }

    const std::string_view rest = rawUrl.substr(schemeSep + 3);
    const auto pathSep = rest.find_first_of("/?#");
    const std::string_view authority =
        (pathSep == std::string_view::npos) ? rest : rest.substr(0, pathSep);
    const std::string_view pathPart =
        (pathSep == std::string_view::npos) ? std::string_view("/") : rest.substr(pathSep);

    if (authority.empty() || authority.find('@') != std::string_view::npos) {
        return Result<NetworkUrl>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.network.disallowed_credentials",
                      "Embedded credentials or empty host are forbidden in URLs", false));
    }

    std::string_view hostView = authority;
    std::optional<std::uint16_t> port;
    if (!authority.empty() && authority.front() == '[') {
        const auto closeBracket = authority.find(']');
        if (closeBracket == std::string_view::npos) {
            return Result<NetworkUrl>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                     "error.network.invalid_host",
                                                     "Malformed IPv6 host", false));
        }
        hostView = authority.substr(0, closeBracket + 1);
        const std::string_view after = authority.substr(closeBracket + 1);
        if (!after.empty()) {
            if (after.front() != ':' || after.size() == 1) {
                return Result<NetworkUrl>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                         "error.network.invalid_port",
                                                         "Malformed port", false));
            }
            unsigned int p = 0;
            const auto res = std::from_chars(after.data() + 1, after.data() + after.size(), p);
            if (res.ec != std::errc{} || res.ptr != after.data() + after.size() || p == 0 ||
                p > 65535) {
                return Result<NetworkUrl>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                         "error.network.invalid_port",
                                                         "Port out of range", false));
            }
            port = static_cast<std::uint16_t>(p);
        }
    } else {
        const auto colon = authority.rfind(':');
        if (colon != std::string_view::npos) {
            hostView = authority.substr(0, colon);
            const std::string_view portStr = authority.substr(colon + 1);
            if (portStr.empty()) {
                return Result<NetworkUrl>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                         "error.network.invalid_port", "Empty port",
                                                         false));
            }
            unsigned int p = 0;
            const auto res = std::from_chars(portStr.data(), portStr.data() + portStr.size(), p);
            if (res.ec != std::errc{} || res.ptr != portStr.data() + portStr.size() || p == 0 ||
                p > 65535) {
                return Result<NetworkUrl>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                         "error.network.invalid_port",
                                                         "Port out of range", false));
            }
            port = static_cast<std::uint16_t>(p);
        }
    }

    if (hostView.empty()) {
        return Result<NetworkUrl>::err(makeError(
            ErrorCode::ConfigurationInvalid, "error.network.invalid_host", "Empty host", false));
    }

    NetworkUrl out;
    out.scheme = scheme;
    out.host = toLowerAscii(hostView);
    out.port = port;
    out.pathAndQuery = std::string(pathPart);
    out.rawNormalized = out.redactedHostOnly() + out.pathAndQuery;
    return Result<NetworkUrl>::ok(std::move(out));
}

std::string NetworkUrl::redactedHostOnly() const {
    std::string out = scheme + "://" + host;
    if (port.has_value()) {
        out += ":" + std::to_string(*port);
    }
    return out;
}

bool NetworkStreamPolicy::requiresConfirmation(const NetworkUrl& url) const {
    if (url.scheme == "https" && alwaysAllowHttps_) {
        return false;
    }
    return confirmedHosts_.find(url.host) == confirmedHosts_.end();
}

void NetworkStreamPolicy::confirmHostForSession(std::string_view host) {
    confirmedHosts_.insert(toLowerAscii(host));
}

void NetworkStreamPolicy::clearSessionConfirmations() noexcept {
    confirmedHosts_.clear();
}

std::vector<std::pair<std::string, std::string>>
NetworkStreamPolicy::mpvNetworkOptions(const NetworkOptionsConfig& cfg) {
    const int timeout = std::clamp(cfg.timeoutSeconds, 1, 120);
    return {
        {"network-timeout", std::to_string(timeout)},
        {"tls-verify", cfg.tlsVerify ? "yes" : "no"},
        {"ytdl", cfg.allowYtdlHooks ? "yes" : "no"},
        {"user-agent", cfg.userAgent.empty() ? "AuroraPlayer/0.1" : cfg.userAgent},
    };
}

NetworkStreamErrorKind NetworkStreamPolicy::classifyHttpStatus(int statusCode) noexcept {
    if (statusCode >= 400 && statusCode < 500) {
        return NetworkStreamErrorKind::HttpClientError;
    }
    if (statusCode >= 500 && statusCode < 600) {
        return NetworkStreamErrorKind::HttpServerError;
    }
    return NetworkStreamErrorKind::None;
}

} // namespace aurora::domain::playback
