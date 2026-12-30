#include <aurora/domain/security/InputValidators.hpp>
#include <aurora/platform/AuroraUriHandler.hpp>
#include <cctype>
#include <optional>

namespace aurora::platform {

namespace {

using UriResult = aurora::domain::errors::Result<ParsedAuroraUri>;

int hexVal(char ch) {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return 10 + (ch - 'a');
    }
    if (ch >= 'A' && ch <= 'F') {
        return 10 + (ch - 'A');
    }
    return -1;
}

std::optional<std::string> percentDecode(std::string_view input) {
    std::string out;
    out.reserve(input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        const char ch = input[i];
        if (ch == '%') {
            if (i + 2 >= input.size()) {
                return std::nullopt;
            }
            const int hi = hexVal(input[i + 1]);
            const int lo = hexVal(input[i + 2]);
            if (hi < 0 || lo < 0) {
                return std::nullopt;
            }
            const auto decoded = static_cast<unsigned char>((hi << 4) | lo);
            if (decoded < 0x20 || decoded == 0x7F) {
                return std::nullopt;
            }
            out.push_back(static_cast<char>(decoded));
            i += 2;
        } else {
            out.push_back(ch);
        }
    }
    return out;
}

bool startsWithCaseInsensitive(std::string_view text, std::string_view prefix) {
    if (text.size() < prefix.size()) {
        return false;
    }
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        const auto a = static_cast<unsigned char>(text[i]);
        const auto b = static_cast<unsigned char>(prefix[i]);
        if (std::tolower(a) != std::tolower(b)) {
            return false;
        }
    }
    return true;
}

} // namespace

bool canRegisterUriScheme(const AuroraUriSettings& settings) {
    return settings.enabled && !settings.portableMode;
}

UriResult parseAuroraOpenUri(std::string_view rawUri, const AuroraUriSettings& settings) {
    if (!settings.enabled) {
        return UriResult::err(aurora::domain::errors::makeError(
            aurora::domain::errors::ErrorCode::PlatformPermissionDenied,
            "error.platform.uri_scheme_disabled", "aurora URI scheme is disabled"));
    }
    if (rawUri.empty() || rawUri.size() > 4096) {
        return UriResult::err(aurora::domain::errors::makeError(
            aurora::domain::errors::ErrorCode::NetworkInvalidUrl,
            "error.platform.uri_invalid_length", "aurora URI empty or exceeds maximum length"));
    }
    for (char ch : rawUri) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch < 0x20 || uch == 0x7F || std::isspace(uch) != 0) {
            return UriResult::err(aurora::domain::errors::makeError(
                aurora::domain::errors::ErrorCode::NetworkInvalidUrl,
                "error.platform.uri_invalid_chars",
                "aurora URI contains control or whitespace characters"));
        }
    }

    static constexpr std::string_view kPrefix = "aurora://open?";
    if (!startsWithCaseInsensitive(rawUri, kPrefix)) {
        return UriResult::err(aurora::domain::errors::makeError(
            aurora::domain::errors::ErrorCode::NetworkInvalidUrl,
            "error.platform.uri_unsupported_action", "only aurora://open?url=... is supported"));
    }

    const std::string_view query = rawUri.substr(kPrefix.size());
    static constexpr std::string_view kUrlParam = "url=";
    if (!query.starts_with(kUrlParam) || query.find('&') != std::string_view::npos) {
        return UriResult::err(aurora::domain::errors::makeError(
            aurora::domain::errors::ErrorCode::NetworkInvalidUrl,
            "error.platform.uri_invalid_query", "query must contain only url parameter"));
    }

    const std::string_view encodedTarget = query.substr(kUrlParam.size());
    const auto decoded = percentDecode(encodedTarget);
    if (!decoded.has_value() || decoded->empty()) {
        return UriResult::err(aurora::domain::errors::makeError(
            aurora::domain::errors::ErrorCode::NetworkInvalidUrl,
            "error.platform.uri_invalid_encoding", "invalid percent encoding in url parameter"));
    }

    aurora::domain::security::UrlValidationOptions opts;
    opts.allowedSchemes = {"https", "http"};
    opts.allowUserInfo = false;
    auto validated = aurora::domain::security::validateSafeUrl(*decoded, opts);
    if (!validated.isOk()) {
        return UriResult::err(validated.error());
    }

    const auto safety = aurora::domain::security::inspectUrlDisplaySafety(validated.value());
    return UriResult::ok(ParsedAuroraUri{
        validated.value(),
        safety.displayHost,
        safety.hasIdnOrHomographRisk,
    });
}

} // namespace aurora::platform
