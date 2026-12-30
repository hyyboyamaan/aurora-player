#include "aurora/domain/security/InputValidators.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>

namespace aurora::domain::security {

namespace {

using errors::ErrorCode;
using errors::makeError;
using errors::Result;

constexpr std::array<std::string_view, 22> kWindowsReservedNames{
    "CON",  "PRN",  "AUX",  "NUL",  "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7",
    "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9",
};

[[nodiscard]] std::string toUpperAscii(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(ch))));
    }
    return out;
}

[[nodiscard]] std::string toLowerAscii(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char ch : text) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

[[nodiscard]] bool isWindowsReservedSegment(std::string_view seg) {
    const auto dot = seg.find('.');
    const auto base = toUpperAscii(dot == std::string_view::npos ? seg : seg.substr(0, dot));
    return std::find(kWindowsReservedNames.begin(), kWindowsReservedNames.end(), base) !=
           kWindowsReservedNames.end();
}

[[nodiscard]] bool isPrivateHost(std::string_view lowerHost) {
    return lowerHost == "localhost" || lowerHost == "127.0.0.1" || lowerHost == "::1" ||
           lowerHost == "0.0.0.0" || lowerHost == "169.254.169.254" ||
           lowerHost.starts_with("10.") || lowerHost.starts_with("127.") ||
           lowerHost.starts_with("192.168.");
}

} // namespace

Result<std::string> validateSafePath(std::string_view path, const PathValidationOptions& opts,
                                     bool isSymlink) {
    if (path.empty() || path.size() > opts.maxLength) {
        return Result<std::string>::err(
            makeError(ErrorCode::FileReadFailed, "error.input.path_invalid",
                      "Path is empty or exceeds maximum length", false));
    }
    if (isSymlink && !opts.allowSymlink) {
        return Result<std::string>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                                  "error.input.symlink_blocked",
                                                  "Symlinks are blocked by path policy", false));
    }
    for (char ch : path) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch < 0x20U || uch == 0x7fU) {
            return Result<std::string>::err(
                makeError(ErrorCode::FileReadFailed, "error.input.path_invalid",
                          "Path contains control or NUL characters", false));
        }
    }

    std::string normalized(path);
    std::replace(normalized.begin(), normalized.end(), '\\', '/');

    if (normalized.starts_with("//")) {
        if (!opts.allowUnc) {
            return Result<std::string>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                                      "error.input.unc_blocked",
                                                      "UNC paths are disallowed", false));
        }
    }

    bool hasDrivePrefix = false;
    if (normalized.size() >= 2 && std::isalpha(static_cast<unsigned char>(normalized[0])) &&
        normalized[1] == ':') {
        if (!opts.allowWindowsDrive) {
            return Result<std::string>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                                      "error.input.drive_blocked",
                                                      "Windows drive prefix disallowed", false));
        }
        hasDrivePrefix = true;
    }

    const bool isAbsolute = normalized.starts_with("/") ||
                            (hasDrivePrefix && normalized.size() >= 3 && normalized[2] == '/');
    if (isAbsolute && !opts.allowAbsolute) {
        return Result<std::string>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                                  "error.input.absolute_blocked",
                                                  "Absolute paths are disallowed", false));
    }

    std::size_t idx = hasDrivePrefix ? 2 : 0;
    while (idx < normalized.size()) {
        if (normalized[idx] == '/') {
            ++idx;
            continue;
        }
        const auto nextSlash = normalized.find('/', idx);
        const auto seg = (nextSlash == std::string::npos)
                             ? std::string_view(normalized).substr(idx)
                             : std::string_view(normalized).substr(idx, nextSlash - idx);
        if (seg == "..") {
            return Result<std::string>::err(
                makeError(ErrorCode::PlatformPermissionDenied, "error.input.path_traversal",
                          "Parent directory traversal ('..') rejected", false));
        }
        if (isWindowsReservedSegment(seg)) {
            return Result<std::string>::err(
                makeError(ErrorCode::PlatformPermissionDenied, "error.input.reserved_name",
                          "Windows reserved device name rejected", false));
        }
        if (nextSlash == std::string::npos) {
            break;
        }
        idx = nextSlash + 1;
    }

    return Result<std::string>::ok(std::move(normalized));
}

Result<std::string> validateSafeUrl(std::string_view url, const UrlValidationOptions& opts) {
    if (url.empty() || url.size() > opts.maxLength) {
        return Result<std::string>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                                  "error.input.url_invalid",
                                                  "URL is empty or exceeds maximum length", false));
    }
    for (char ch : url) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch <= 0x20U || uch == 0x7fU) {
            return Result<std::string>::err(
                makeError(ErrorCode::FileUnsupportedFormat, "error.input.url_invalid",
                          "URL contains whitespace or control chars", false));
        }
    }

    const auto schemeEnd = url.find("://");
    if (schemeEnd == std::string_view::npos || schemeEnd == 0) {
        return Result<std::string>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                                  "error.input.url_invalid", "Missing URL scheme",
                                                  false));
    }

    const std::string scheme = toLowerAscii(url.substr(0, schemeEnd));
    if (std::find(opts.allowedSchemes.begin(), opts.allowedSchemes.end(), scheme) ==
        opts.allowedSchemes.end()) {
        return Result<std::string>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.input.scheme_blocked",
                      "URL scheme is not allow-listed: " + scheme, false));
    }

    const auto afterScheme = url.substr(schemeEnd + 3);
    const auto pathStart = afterScheme.find_first_of("/?#");
    const auto authority =
        (pathStart == std::string_view::npos) ? afterScheme : afterScheme.substr(0, pathStart);
    if (authority.empty()) {
        return Result<std::string>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                                  "error.input.url_invalid", "Missing URL host",
                                                  false));
    }

    const auto atPos = authority.rfind('@');
    std::string_view hostPort = authority;
    if (atPos != std::string_view::npos) {
        if (!opts.allowUserInfo) {
            return Result<std::string>::err(
                makeError(ErrorCode::PlatformPermissionDenied, "error.input.url_userinfo_blocked",
                          "Embedded userinfo in URL is disallowed", false));
        }
        hostPort = authority.substr(atPos + 1);
    }

    std::string_view host = hostPort;
    if (!hostPort.empty() && hostPort.front() == '[') {
        const auto close = hostPort.find(']');
        if (close == std::string_view::npos) {
            return Result<std::string>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                                      "error.input.url_invalid",
                                                      "Malformed IPv6 host", false));
        }
        host = hostPort.substr(1, close - 1);
    } else if (const auto colon = hostPort.find(':'); colon != std::string_view::npos) {
        const auto portStr = hostPort.substr(colon + 1);
        std::uint32_t port = 0;
        const auto [ptr, ec] =
            std::from_chars(portStr.data(), portStr.data() + portStr.size(), port);
        if (ec != std::errc{} || ptr != portStr.data() + portStr.size() || port == 0 ||
            port > 65535U) {
            return Result<std::string>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                                      "error.input.url_port_invalid",
                                                      "URL port out of range", false));
        }
        host = hostPort.substr(0, colon);
    }

    if (host.empty()) {
        return Result<std::string>::err(makeError(
            ErrorCode::FileUnsupportedFormat, "error.input.url_invalid", "Empty URL host", false));
    }

    if (!opts.allowPrivateHosts && isPrivateHost(toLowerAscii(host))) {
        return Result<std::string>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                                  "error.input.ssrf_blocked",
                                                  "Private or loopback host blocked", false));
    }

    return Result<std::string>::ok(std::string(url));
}

UrlDisplaySafety inspectUrlDisplaySafety(std::string_view url) {
    UrlDisplaySafety out;
    const auto schemeEnd = url.find("://");
    if (schemeEnd == std::string_view::npos) {
        return out;
    }
    const auto afterScheme = url.substr(schemeEnd + 3);
    const auto pathStart = afterScheme.find_first_of("/?#");
    auto authority =
        (pathStart == std::string_view::npos) ? afterScheme : afterScheme.substr(0, pathStart);
    if (const auto atPos = authority.rfind('@'); atPos != std::string_view::npos) {
        authority = authority.substr(atPos + 1);
    }
    const auto colon = authority.find(':');
    const auto host = (colon == std::string_view::npos) ? authority : authority.substr(0, colon);
    out.displayHost = std::string(host);

    const std::string lower = toLowerAscii(host);
    if (lower.find("xn--") != std::string::npos) {
        out.hasIdnOrHomographRisk = true;
        return out;
    }
    for (char ch : host) {
        if (static_cast<unsigned char>(ch) >= 0x80U) {
            out.hasIdnOrHomographRisk = true;
            break;
        }
    }
    return out;
}

Result<void> validateArchiveEntry(std::string_view entryPath, std::uint64_t uncompressedSize,
                                  std::uint64_t compressedSize, bool isSymlink,
                                  const ArchiveEntryLimits& limits) {
    PathValidationOptions pathOpts;
    pathOpts.allowAbsolute = false;
    pathOpts.allowWindowsDrive = false;
    pathOpts.allowUnc = false;
    pathOpts.allowSymlink = limits.allowSymlinks;
    pathOpts.maxLength = 256;

    auto pathRes = validateSafePath(entryPath, pathOpts, isSymlink);
    if (pathRes.isErr()) {
        return Result<void>::err(pathRes.error());
    }
    if (uncompressedSize > limits.maxFileBytes) {
        return Result<void>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                           "error.input.archive_oversized",
                                           "Archive entry exceeds maximum file size", false));
    }
    if (uncompressedSize > 0 &&
        (compressedSize == 0 || uncompressedSize > compressedSize * limits.maxCompressionRatio)) {
        return Result<void>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.input.archive_zip_bomb",
                      "Archive entry compression ratio exceeds safety limit", false));
    }
    return Result<void>::ok();
}

} // namespace aurora::domain::security
