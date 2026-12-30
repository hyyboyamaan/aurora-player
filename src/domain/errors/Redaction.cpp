#include "aurora/domain/errors/Redaction.hpp"

#include <cstddef>
#include <string>

namespace aurora::domain::errors {

namespace {

constexpr bool isStopChar(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f' || c == '"' ||
           c == '\'' || c == '<' || c == '>';
}

constexpr bool isAlpha(char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

constexpr bool isDigit(char c) noexcept {
    return c >= '0' && c <= '9';
}

constexpr bool isSchemeRest(char c) noexcept {
    return isAlpha(c) || isDigit(c) || c == '+' || c == '.' || c == '-';
}

constexpr bool isPrefixBoundary(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f' || c == '"' ||
           c == '\'' || c == '=' || c == '(';
}

std::size_t scanNonStop(std::string_view input, std::size_t pos) noexcept {
    while (pos < input.size() && !isStopChar(input[pos])) {
        ++pos;
    }
    return pos;
}

[[nodiscard]] bool startsWithCaseInsensitive(std::string_view haystack, std::size_t pos,
                                             std::string_view needle) noexcept {
    if (pos + needle.size() > haystack.size()) {
        return false;
    }
    for (std::size_t i = 0; i < needle.size(); ++i) {
        auto a = static_cast<unsigned char>(haystack[pos + i]);
        auto b = static_cast<unsigned char>(needle[i]);
        if (a >= 'A' && a <= 'Z') {
            a = static_cast<unsigned char>(a - 'A' + 'a');
        }
        if (b >= 'A' && b <= 'Z') {
            b = static_cast<unsigned char>(b - 'A' + 'a');
        }
        if (a != b) {
            return false;
        }
    }
    return true;
}

} // namespace

std::string redactSensitiveText(std::string_view input) {
    if (input.empty()) {
        return {};
    }

    std::string out;
    out.reserve(input.size());
    const std::size_t n = input.size();

    for (std::size_t i = 0; i < n;) {
        // 0. Bearer headers and secret key=value tokens
        if (startsWithCaseInsensitive(input, i, "bearer ") && i + 7 < n &&
            !isStopChar(input[i + 7])) {
            out.append("Bearer <redacted>");
            i = scanNonStop(input, i + 7);
            continue;
        }
        bool matchedSecret = false;
        for (const std::string_view key :
             {"password=", "token=", "secret=", "api_key=", "apikey="}) {
            if ((i == 0 || isPrefixBoundary(input[i - 1]) || input[i - 1] == '&' ||
                 input[i - 1] == '?') &&
                startsWithCaseInsensitive(input, i, key) && i + key.size() < n &&
                !isStopChar(input[i + key.size()])) {
                out.append(input.substr(i, key.size()));
                out.append("<redacted>");
                std::size_t k = i + key.size();
                while (k < n && !isStopChar(input[k]) && input[k] != '&') {
                    ++k;
                }
                i = k;
                matchedSecret = true;
                break;
            }
        }
        if (matchedSecret) {
            continue;
        }

        // 1. URLs with schemes: [a-zA-Z][a-zA-Z0-9+.-]*://[^\s"'<>]+
        if (isAlpha(input[i])) {
            std::size_t k = i + 1;
            while (k < n && isSchemeRest(input[k])) {
                ++k;
            }
            if (k + 3 < n && input[k] == ':' && input[k + 1] == '/' && input[k + 2] == '/' &&
                !isStopChar(input[k + 3])) {
                out.append("<redacted-url>");
                i = scanNonStop(input, k + 3);
                continue;
            }
        }

        // 2. Windows UNC paths: \\server\share...
        if (i + 3 < n && input[i] == '\\' && input[i + 1] == '\\' && !isStopChar(input[i + 2]) &&
            input[i + 2] != '\\') {
            std::size_t k = i + 3;
            while (k < n && !isStopChar(input[k]) && input[k] != '\\') {
                ++k;
            }
            if (k + 1 < n && input[k] == '\\' && !isStopChar(input[k + 1])) {
                out.append("<redacted-path>");
                i = scanNonStop(input, k + 1);
                continue;
            }
        }

        // 3. Windows drive paths: C:\... or D:/...
        if (i + 3 < n && isAlpha(input[i]) && input[i + 1] == ':' &&
            (input[i + 2] == '/' || input[i + 2] == '\\') && !isStopChar(input[i + 3])) {
            out.append("<redacted-path>");
            i = scanNonStop(input, i + 3);
            continue;
        }

        const bool atBoundary = (i == 0 || isPrefixBoundary(input[i - 1]));

        // 4. Home-relative paths: ~/...
        if (atBoundary && i + 2 < n && input[i] == '~' && input[i + 1] == '/' &&
            !isStopChar(input[i + 2])) {
            out.append("<redacted-path>");
            i = scanNonStop(input, i + 2);
            continue;
        }

        // 5. POSIX absolute paths with >= 2 segments: /dir/file...
        if (atBoundary && input[i] == '/') {
            std::size_t k = i + 1;
            while (k < n && !isStopChar(input[k]) && input[k] != '/') {
                ++k;
            }
            if (k > i + 1 && k + 1 < n && input[k] == '/' && !isStopChar(input[k + 1])) {
                out.append("<redacted-path>");
                i = scanNonStop(input, k + 1);
                continue;
            }
        }

        out.push_back(input[i]);
        ++i;
    }

    return out;
}

std::string redactUrlToSchemeHost(std::string_view url) {
    const auto schemeEnd = url.find("://");
    if (schemeEnd == std::string_view::npos || schemeEnd == 0) {
        return "<redacted-url>";
    }
    const auto scheme = url.substr(0, schemeEnd);
    const auto afterScheme = url.substr(schemeEnd + 3);
    const auto pathStart = afterScheme.find_first_of("/?#");
    auto authority =
        (pathStart == std::string_view::npos) ? afterScheme : afterScheme.substr(0, pathStart);
    const auto atPos = authority.rfind('@');
    if (atPos != std::string_view::npos) {
        authority = authority.substr(atPos + 1);
    }
    if (authority.empty()) {
        return "<redacted-url>";
    }
    return std::string(scheme) + "://" + std::string(authority);
}

} // namespace aurora::domain::errors
