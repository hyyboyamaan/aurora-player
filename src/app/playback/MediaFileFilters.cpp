#include "aurora/app/playback/MediaFileFilters.hpp"

#include "aurora/app/playback/SubtitleLoader.hpp"
#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace aurora::app::playback {

using namespace aurora::domain::errors;

namespace {

constexpr std::string_view kVideoExts[] = {".mp4", ".mkv", ".webm", ".avi", ".mov",
                                           ".m4v", ".ts",  ".m2ts", ".flv", ".wmv"};
constexpr std::string_view kAudioExts[] = {".mp3",  ".flac", ".aac", ".m4a",  ".ogg",
                                           ".opus", ".wav",  ".wma", ".alac", ".aiff"};
constexpr std::string_view kPlaylistExts[] = {".m3u", ".m3u8", ".pls", ".xspf"};
constexpr std::string_view kSubtitleExts[] = {".srt", ".ass", ".ssa", ".vtt", ".sub"};

std::string toLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (const char ch : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

std::string buildQtFilter(std::string_view label, const std::vector<std::string_view>& exts) {
    std::string out(label);
    out += " (";
    bool first = true;
    for (const auto ext : exts) {
        if (!first) {
            out += ' ';
        }
        first = false;
        if (ext == "*") {
            out += "*";
        } else {
            out += '*';
            out.append(ext);
        }
    }
    out += ')';
    return out;
}

template <std::size_t N>
bool matchesAnyExt(std::string_view lowerPath, const std::string_view (&exts)[N]) noexcept {
    for (const auto ext : exts) {
        if (lowerPath.size() >= ext.size() &&
            lowerPath.substr(lowerPath.size() - ext.size()) == ext) {
            return true;
        }
    }
    return false;
}

} // namespace

const std::vector<MediaFilterSpec>& mediaFilterSpecs() {
    static const std::vector<MediaFilterSpec> kSpecs = []() {
        std::vector<MediaFilterSpec> specs;

        std::vector<std::string_view> video(std::begin(kVideoExts), std::end(kVideoExts));
        std::vector<std::string_view> audio(std::begin(kAudioExts), std::end(kAudioExts));
        std::vector<std::string_view> playlists(std::begin(kPlaylistExts), std::end(kPlaylistExts));
        std::vector<std::string_view> subtitles(std::begin(kSubtitleExts), std::end(kSubtitleExts));
        std::vector<std::string_view> all{"*"};

        specs.push_back(MediaFilterSpec{
            .label = "Video",
            .extensions = video,
            .qtNameFilter = buildQtFilter("Video Files", video),
        });
        specs.push_back(MediaFilterSpec{
            .label = "Audio",
            .extensions = audio,
            .qtNameFilter = buildQtFilter("Audio Files", audio),
        });
        specs.push_back(MediaFilterSpec{
            .label = "Playlists",
            .extensions = playlists,
            .qtNameFilter = buildQtFilter("Playlists", playlists),
        });
        specs.push_back(MediaFilterSpec{
            .label = "Subtitles",
            .extensions = subtitles,
            .qtNameFilter = buildQtFilter("Subtitles", subtitles),
        });
        specs.push_back(MediaFilterSpec{
            .label = "All files",
            .extensions = all,
            .qtNameFilter = buildQtFilter("All Files", all),
        });
        return specs;
    }();
    return kSpecs;
}

std::vector<std::string> qtNameFiltersForMode(FileOpenMode mode) {
    const auto& specs = mediaFilterSpecs();
    if (mode == FileOpenMode::Subtitle) {
        return {specs[3].qtNameFilter, specs[4].qtNameFilter};
    }
    // Combined media filter first for convenience, followed by individual groups from single
    // source.
    std::vector<std::string_view> combined;
    for (std::size_t i = 0; i < 3; ++i) {
        combined.insert(combined.end(), specs[i].extensions.begin(), specs[i].extensions.end());
    }
    std::vector<std::string> out;
    out.push_back(buildQtFilter("Media Files", combined));
    for (const auto& spec : specs) {
        out.push_back(spec.qtNameFilter);
    }
    return out;
}

MediaFileKind classifyMediaExtension(std::string_view path) noexcept {
    const std::string lower = toLowerAscii(path);
    if (matchesAnyExt(lower, kVideoExts)) {
        return MediaFileKind::Video;
    }
    if (matchesAnyExt(lower, kAudioExts)) {
        return MediaFileKind::Audio;
    }
    if (matchesAnyExt(lower, kPlaylistExts)) {
        return MediaFileKind::Playlist;
    }
    if (isAllowedSubtitleExtension(path)) {
        return MediaFileKind::Subtitle;
    }
    return MediaFileKind::Unknown;
}

bool isSupportedMediaExtension(std::string_view path) noexcept {
    const auto kind = classifyMediaExtension(path);
    return kind == MediaFileKind::Video || kind == MediaFileKind::Audio ||
           kind == MediaFileKind::Playlist;
}

bool naturalLess(std::string_view lhs, std::string_view rhs) noexcept {
    std::size_t i = 0;
    std::size_t j = 0;
    while (i < lhs.size() && j < rhs.size()) {
        const unsigned char ca = static_cast<unsigned char>(lhs[i]);
        const unsigned char cb = static_cast<unsigned char>(rhs[j]);
        if (std::isdigit(ca) && std::isdigit(cb)) {
            while (i < lhs.size() && lhs[i] == '0') {
                ++i;
            }
            while (j < rhs.size() && rhs[j] == '0') {
                ++j;
            }
            std::size_t startA = i;
            std::size_t startB = j;
            while (i < lhs.size() && std::isdigit(static_cast<unsigned char>(lhs[i]))) {
                ++i;
            }
            while (j < rhs.size() && std::isdigit(static_cast<unsigned char>(rhs[j]))) {
                ++j;
            }
            const std::size_t lenA = i - startA;
            const std::size_t lenB = j - startB;
            if (lenA != lenB) {
                return lenA < lenB;
            }
            for (std::size_t k = 0; k < lenA; ++k) {
                if (lhs[startA + k] != rhs[startB + k]) {
                    return lhs[startA + k] < rhs[startB + k];
                }
            }
        } else {
            const int la = std::tolower(ca);
            const int lb = std::tolower(cb);
            if (la != lb) {
                return la < lb;
            }
            ++i;
            ++j;
        }
    }
    return (lhs.size() - i) < (rhs.size() - j);
}

Result<void> validateLocalMediaFile(std::string_view path) {
    if (path.empty()) {
        return Result<void>::err(
            makeError(ErrorCode::FileNotFound, "error.file.missing", "empty path"));
    }

    const std::filesystem::path fsPath{std::u8string(path.begin(), path.end())};
    std::error_code ec;
    const bool exists = std::filesystem::exists(fsPath, ec);
    if (ec) {
        if (ec == std::errc::permission_denied) {
            return Result<void>::err(makeError(ErrorCode::FilePermissionDenied,
                                               "error.file.permission_denied",
                                               "permission denied"));
        }
        return Result<void>::err(
            makeError(ErrorCode::FileReadFailed, "error.file.read_failed", "stat failed"));
    }
    if (!exists) {
        return Result<void>::err(
            makeError(ErrorCode::FileNotFound, "error.file.missing", "file not found"));
    }

    if (!isSupportedMediaExtension(path)) {
        return Result<void>::err(makeError(ErrorCode::FileUnsupportedFormat,
                                           "error.file.unsupported_format",
                                           "unsupported media extension"));
    }

    std::ifstream probe(fsPath, std::ios::binary);
    if (!probe.is_open()) {
        return Result<void>::err(makeError(ErrorCode::FilePermissionDenied,
                                           "error.file.permission_denied",
                                           "cannot open file for reading"));
    }

    return Result<void>::ok();
}

std::vector<std::string> filterAndSortMediaPaths(const std::vector<std::string>& candidates) {
    std::vector<std::string> out;
    out.reserve(candidates.size());
    for (const auto& candidate : candidates) {
        if (isSupportedMediaExtension(candidate)) {
            out.push_back(candidate);
        }
    }
    std::sort(out.begin(), out.end(),
              [](const std::string& a, const std::string& b) { return naturalLess(a, b); });
    return out;
}

Result<std::vector<std::string>> enumerateSupportedFolderMedia(std::string_view folderPath) {
    if (folderPath.empty()) {
        return Result<std::vector<std::string>>::err(
            makeError(ErrorCode::FileNotFound, "error.file.missing", "empty folder path"));
    }

    const std::filesystem::path fsFolder{std::u8string(folderPath.begin(), folderPath.end())};
    std::error_code ec;
    if (!std::filesystem::exists(fsFolder, ec)) {
        if (ec == std::errc::permission_denied) {
            return Result<std::vector<std::string>>::err(makeError(
                ErrorCode::FilePermissionDenied, "error.file.permission_denied", "folder denied"));
        }
        return Result<std::vector<std::string>>::err(
            makeError(ErrorCode::FileNotFound, "error.file.missing", "folder not found"));
    }
    if (!std::filesystem::is_directory(fsFolder, ec) || ec) {
        return Result<std::vector<std::string>>::err(
            makeError(ErrorCode::FileReadFailed, "error.file.read_failed", "not a directory"));
    }

    std::vector<std::string> candidates;
    std::filesystem::directory_iterator it(fsFolder, ec);
    if (ec) {
        const ErrorCode code = (ec == std::errc::permission_denied)
                                   ? ErrorCode::FilePermissionDenied
                                   : ErrorCode::FileReadFailed;
        const std::string key = (code == ErrorCode::FilePermissionDenied)
                                    ? "error.file.permission_denied"
                                    : "error.file.read_failed";
        return Result<std::vector<std::string>>::err(
            makeError(code, key, "failed to enumerate folder"));
    }

    for (const auto& entry : it) {
        std::error_code entryEc;
        if (!entry.is_regular_file(entryEc) || entryEc) {
            continue;
        }
        const auto u8 = entry.path().u8string();
        candidates.emplace_back(reinterpret_cast<const char*>(u8.data()), u8.size());
    }

    return Result<std::vector<std::string>>::ok(filterAndSortMediaPaths(candidates));
}

} // namespace aurora::app::playback
