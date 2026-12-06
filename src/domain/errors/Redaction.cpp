#include "aurora/domain/errors/Redaction.hpp"

#include <regex>

namespace aurora::domain::errors {

std::string redactSensitiveText(std::string_view input) {
    if (input.empty()) {
        return {};
    }

    std::string result(input);

    // 1. Redact URLs with schemes (http, https, rtsp, rtmp, smb, ftp, file, etc.)
    static const std::regex kUrlRegex(R"([a-zA-Z][a-zA-Z0-9+.-]*://[^\s"'<>]+)",
                                      std::regex::ECMAScript | std::regex::optimize);
    result = std::regex_replace(result, kUrlRegex, "<redacted-url>");

    // 2. Redact Windows UNC paths (\\server\share\...)
    static const std::regex kUncPathRegex(R"(\\\\[^\s"'<>\\]+\\[^\s"'<>]+)",
                                          std::regex::ECMAScript | std::regex::optimize);
    result = std::regex_replace(result, kUncPathRegex, "<redacted-path>");

    // 3. Redact Windows drive paths (e.g., C:\Users\..., D:/Media/...)
    static const std::regex kWinPathRegex(R"([A-Za-z]:[/\\][^\s"'<>]+)",
                                          std::regex::ECMAScript | std::regex::optimize);
    result = std::regex_replace(result, kWinPathRegex, "<redacted-path>");

    // 4. Redact home-relative paths (~/...)
    static const std::regex kHomePathRegex(R"((^|[\s"'=(])~/[^\s"'<>]+)",
                                           std::regex::ECMAScript | std::regex::optimize);
    result = std::regex_replace(result, kHomePathRegex, "$1<redacted-path>");

    // 5. Redact POSIX absolute paths with >= 2 segments (e.g., /home/user/file, /Users/...)
    static const std::regex kPosixPathRegex(R"((^|[\s"'=(])/[^\s"'<>/]+/[^\s"'<>]+)",
                                            std::regex::ECMAScript | std::regex::optimize);
    result = std::regex_replace(result, kPosixPathRegex, "$1<redacted-path>");

    return result;
}

} // namespace aurora::domain::errors
