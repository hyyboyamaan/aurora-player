#pragma once

#include "aurora/app/IFileOpener.hpp"
#include "aurora/domain/errors/Result.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace aurora::app::playback {

enum class MediaFileKind {
    Unknown = 0,
    Video = 1,
    Audio = 2,
    Playlist = 3,
    Subtitle = 4,
};

struct MediaFilterSpec {
    std::string_view label;
    std::vector<std::string_view> extensions;
    std::string qtNameFilter;
};

/// Single source of truth for file-dialog filters (Video, Audio, Playlists, Subtitles, All files).
[[nodiscard]] const std::vector<MediaFilterSpec>& mediaFilterSpecs();

/// Returns Qt-compatible name filter strings for the requested open mode.
[[nodiscard]] std::vector<std::string> qtNameFiltersForMode(FileOpenMode mode);

/// Classifies a file path or filename by its extension (case-insensitive).
[[nodiscard]] MediaFileKind classifyMediaExtension(std::string_view path) noexcept;

/// Returns true iff path has a supported Video, Audio, or Playlist extension.
[[nodiscard]] bool isSupportedMediaExtension(std::string_view path) noexcept;

/// Numeric-aware natural sort comparator for filenames/paths (e.g., "ep2.mkv" < "ep10.mkv").
[[nodiscard]] bool naturalLess(std::string_view lhs, std::string_view rhs) noexcept;

/// Validates that a local file exists, is readable, and has a supported media extension.
/// Never embeds raw paths in the returned Error.
[[nodiscard]] domain::errors::Result<void> validateLocalMediaFile(std::string_view path);

/// Filters a list of candidate paths to supported media files and sorts them with naturalLess.
[[nodiscard]] std::vector<std::string>
filterAndSortMediaPaths(const std::vector<std::string>& candidates);

/// Enumerates immediate regular files in folderPath that are supported media files, sorted
/// naturally. Returns FileNotFound / FilePermissionDenied on invalid or unreadable folders.
[[nodiscard]] domain::errors::Result<std::vector<std::string>>
enumerateSupportedFolderMedia(std::string_view folderPath);

} // namespace aurora::app::playback
