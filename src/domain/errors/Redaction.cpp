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

} // namespace

std::string redactSensitiveText(std::string_view input) {
    if (input.empty()) {
        return {};
    }

    std::string out;
    out.reserve(input.size());
    const std::size_t n = input.size();

    for (std::size_t i = 0; i < n;) {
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

} // namespace aurora::domain::errors
