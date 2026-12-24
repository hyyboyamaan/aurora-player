#include "aurora/app/playback/M3uPlaylistCodec.hpp"

#include "aurora/domain/errors/ErrorCode.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <sstream>
#include <utility>

namespace aurora::app::playback {

using namespace aurora::domain::errors;
using namespace aurora::domain::media;

namespace {

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

std::string trimAscii(std::string_view s) {
    std::size_t b = 0;
    while (b < s.size() && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r')) {
        ++b;
    }
    std::size_t e = s.size();
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r')) {
        --e;
    }
    return std::string(s.substr(b, e - b));
}

void appendUtf8(std::string& out, std::uint32_t cp) {
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | ((cp >> 6) & 0x1F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | ((cp >> 12) & 0x0F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

std::string decodeToUtf8(std::string_view raw) {
    if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF &&
        static_cast<unsigned char>(raw[1]) == 0xBB && static_cast<unsigned char>(raw[2]) == 0xBF) {
        return std::string(raw.substr(3));
    }
    if (raw.size() >= 2 && ((static_cast<unsigned char>(raw[0]) == 0xFF &&
                             static_cast<unsigned char>(raw[1]) == 0xFE) ||
                            (static_cast<unsigned char>(raw[0]) == 0xFE &&
                             static_cast<unsigned char>(raw[1]) == 0xFF))) {
        const bool le = static_cast<unsigned char>(raw[0]) == 0xFF;
        std::string out;
        for (std::size_t i = 2; i + 1 < raw.size(); i += 2) {
            const std::uint32_t b0 = static_cast<unsigned char>(raw[i]);
            const std::uint32_t b1 = static_cast<unsigned char>(raw[i + 1]);
            const std::uint32_t unit = le ? (b0 | (b1 << 8U)) : ((b0 << 8U) | b1);
            appendUtf8(out, unit);
        }
        return out;
    }
    return std::string(raw);
}

bool hasPathTraversal(std::string_view path) {
    std::string norm(path);
    std::replace(norm.begin(), norm.end(), '\\', '/');
    std::istringstream iss(norm);
    std::string seg;
    int depth = 0;
    while (std::getline(iss, seg, '/')) {
        if (seg.empty() || seg == ".") {
            continue;
        }
        if (seg == "..") {
            --depth;
            if (depth < 0) {
                return true;
            }
        } else {
            ++depth;
        }
    }
    return false;
}

bool isAbsoluteFsPath(std::string_view p) {
    if (p.empty()) {
        return false;
    }
    if (p[0] == '/' || p[0] == '\\') {
        return true;
    }
    return p.size() >= 3 && std::isalpha(static_cast<unsigned char>(p[0])) != 0 && p[1] == ':' &&
           (p[2] == '/' || p[2] == '\\');
}

std::string joinPaths(std::string_view base, std::string_view rel) {
    if (base.empty()) {
        return std::string(rel);
    }
    if (base.back() == '/' || base.back() == '\\') {
        return std::string(base) + std::string(rel);
    }
    return std::string(base) + "/" + std::string(rel);
}

std::string basenameOf(std::string_view path) {
    const std::size_t pos = path.find_last_of("/\\");
    return std::string(
        (pos != std::string_view::npos && pos + 1 < path.size()) ? path.substr(pos + 1) : path);
}

} // namespace

M3uImportSummary M3uPlaylistCodec::importM3u(std::string_view rawBytes,
                                             const M3uImportOptions& options) {
    M3uImportSummary summary;
    const std::string text = decodeToUtf8(rawBytes);

    std::string pendingTitle;
    std::optional<std::chrono::milliseconds> pendingDuration;

    std::size_t start = 0;
    std::size_t lineNumber = 0;
    while (start <= text.size()) {
        const std::size_t nl = text.find('\n', start);
        const std::string_view rawLine = (nl == std::string::npos)
                                             ? std::string_view(text).substr(start)
                                             : std::string_view(text).substr(start, nl - start);
        ++lineNumber;
        if (nl == std::string::npos) {
            start = text.size() + 1;
        } else {
            start = nl + 1;
        }

        if (rawLine.find('\0') != std::string_view::npos) {
            summary.skipped.push_back({lineNumber, "nul_byte"});
            pendingTitle.clear();
            pendingDuration.reset();
            continue;
        }
        if (rawLine.size() > options.maxLineBytes) {
            summary.skipped.push_back({lineNumber, "line_too_long"});
            pendingTitle.clear();
            pendingDuration.reset();
            continue;
        }

        const std::string line = trimAscii(rawLine);
        if (line.empty()) {
            continue;
        }
        if (line[0] == '#') {
            if (line.rfind("#EXTINF:", 0) == 0) {
                const std::size_t comma = line.find(',', 8);
                const std::string durStr =
                    (comma == std::string::npos) ? line.substr(8) : line.substr(8, comma - 8);
                try {
                    const double sec = std::stod(durStr);
                    if (sec > 0.0) {
                        pendingDuration =
                            std::chrono::milliseconds{static_cast<std::int64_t>(sec * 1000.0)};
                    } else {
                        pendingDuration.reset();
                    }
                } catch (...) {
                    pendingDuration.reset();
                }
                pendingTitle = (comma == std::string::npos) ? std::string{}
                                                            : trimAscii(line.substr(comma + 1));
            }
            continue;
        }

        if (summary.accepted.size() >= options.maxEntries) {
            summary.skipped.push_back({lineNumber, "max_entries_exceeded"});
            pendingTitle.clear();
            pendingDuration.reset();
            continue;
        }

        const std::string lower = toLowerAscii(line);
        const std::size_t schemePos = lower.find("://");
        if (schemePos != std::string::npos) {
            const std::string scheme = lower.substr(0, schemePos);
            if (scheme == "http" || scheme == "https") {
                auto loc = MediaLocator::fromNetworkUrl(line);
                if (loc.isErr()) {
                    summary.skipped.push_back({lineNumber, "invalid_network_url"});
                } else {
                    const std::string title =
                        pendingTitle.empty() ? std::string("Stream") : pendingTitle;
                    auto item = MediaItem::create("m3u-" + std::to_string(lineNumber),
                                                  std::move(loc.value()), title, pendingDuration);
                    if (item.isOk()) {
                        summary.accepted.push_back(std::move(item.value()));
                        summary.hasNetworkEntries = true;
                    } else {
                        summary.skipped.push_back({lineNumber, "invalid_media_item"});
                    }
                }
            } else if (scheme == "content") {
                auto loc = MediaLocator::fromContentUri(line);
                if (loc.isErr()) {
                    summary.skipped.push_back({lineNumber, "invalid_content_uri"});
                } else {
                    const std::string title =
                        pendingTitle.empty() ? std::string("Media") : pendingTitle;
                    auto item = MediaItem::create("m3u-" + std::to_string(lineNumber),
                                                  std::move(loc.value()), title, pendingDuration);
                    if (item.isOk()) {
                        summary.accepted.push_back(std::move(item.value()));
                    } else {
                        summary.skipped.push_back({lineNumber, "invalid_media_item"});
                    }
                }
            } else if (scheme == "file") {
                if (options.untrustedSource) {
                    summary.skipped.push_back({lineNumber, "untrusted_file_uri"});
                } else {
                    std::string pathPart = line.substr(7);
                    auto loc = MediaLocator::fromLocalPath(pathPart);
                    if (loc.isOk()) {
                        const std::string title =
                            pendingTitle.empty() ? basenameOf(pathPart) : pendingTitle;
                        auto item =
                            MediaItem::create("m3u-" + std::to_string(lineNumber),
                                              std::move(loc.value()), title, pendingDuration);
                        if (item.isOk()) {
                            summary.accepted.push_back(std::move(item.value()));
                        }
                    } else {
                        summary.skipped.push_back({lineNumber, "invalid_file_uri"});
                    }
                }
            } else {
                summary.skipped.push_back({lineNumber, "unsupported_scheme"});
            }
            pendingTitle.clear();
            pendingDuration.reset();
            continue;
        }

        // Reject other colon schemes like javascript:foo or data:text/plain
        const std::size_t colon = lower.find(':');
        if (colon != std::string::npos && colon > 1) {
            summary.skipped.push_back({lineNumber, "unsupported_scheme"});
            pendingTitle.clear();
            pendingDuration.reset();
            continue;
        }

        std::string resolvedPath = line;
        const bool isAbs = isAbsoluteFsPath(line);
        if (!isAbs) {
            if (options.untrustedSource && hasPathTraversal(line)) {
                summary.skipped.push_back({lineNumber, "path_traversal"});
                pendingTitle.clear();
                pendingDuration.reset();
                continue;
            }
            if (!options.baseDir.empty()) {
                resolvedPath = joinPaths(options.baseDir, line);
            }
        } else if (options.untrustedSource && !options.baseDir.empty()) {
            std::string normLine = line;
            std::string normBase = options.baseDir;
            std::replace(normLine.begin(), normLine.end(), '\\', '/');
            std::replace(normBase.begin(), normBase.end(), '\\', '/');
            if (normLine.rfind(normBase, 0) != 0) {
                summary.skipped.push_back({lineNumber, "outside_base_dir"});
                pendingTitle.clear();
                pendingDuration.reset();
                continue;
            }
        }

        auto loc = MediaLocator::fromLocalPath(resolvedPath);
        if (loc.isErr()) {
            summary.skipped.push_back({lineNumber, "invalid_local_path"});
        } else {
            const std::string title =
                pendingTitle.empty() ? basenameOf(resolvedPath) : pendingTitle;
            auto item = MediaItem::create("m3u-" + std::to_string(lineNumber),
                                          std::move(loc.value()), title, pendingDuration);
            if (item.isOk()) {
                summary.accepted.push_back(std::move(item.value()));
            } else {
                summary.skipped.push_back({lineNumber, "invalid_media_item"});
            }
        }
        pendingTitle.clear();
        pendingDuration.reset();
    }

    return summary;
}

Result<std::string> M3uPlaylistCodec::exportM3u(const std::vector<MediaItem>& items,
                                                const M3uExportOptions& options) {
    std::ostringstream oss;
    if (options.includeExtM3u) {
        oss << "#EXTM3U\n";
    }
    for (const auto& item : items) {
        if (options.includeExtM3u) {
            const std::int64_t sec =
                item.duration().has_value()
                    ? std::max<std::int64_t>(-1, item.duration()->count() / 1000)
                    : -1;
            oss << "#EXTINF:" << sec << "," << item.displayTitle() << "\n";
        }
        std::string outPath(item.locator().rawString());
        if (options.preferRelativePaths && item.locator().isLocalPath() &&
            !options.baseDir.empty()) {
            std::error_code ec;
            const std::filesystem::path rel = std::filesystem::relative(
                std::filesystem::path(outPath), std::filesystem::path(options.baseDir), ec);
            if (!ec && !rel.empty()) {
                outPath = rel.generic_string();
            }
        }
        oss << outPath << "\n";
    }
    return Result<std::string>::ok(oss.str());
}

} // namespace aurora::app::playback
