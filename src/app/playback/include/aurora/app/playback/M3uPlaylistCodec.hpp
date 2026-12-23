#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/media/MediaItem.hpp"
#include "aurora/domain/playlist/Playlist.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::app::playback {

struct M3uImportOptions {
    std::string baseDir{};
    bool untrustedSource{true};
    std::size_t maxEntries{domain::playlist::PlaylistLimits::kMaxEntries};
    std::size_t maxLineBytes{domain::playlist::PlaylistLimits::kMaxLocatorLength};
};

struct M3uExportOptions {
    std::string baseDir{};
    bool preferRelativePaths{false};
    bool includeExtM3u{true};
};

struct M3uSkippedEntry {
    std::size_t lineNumber{0};
    std::string reason{};
};

struct M3uImportSummary {
    std::vector<domain::media::MediaItem> accepted{};
    std::vector<M3uSkippedEntry> skipped{};
    bool hasNetworkEntries{false};
};

/// Strict, offline-only M3U/M3U8 parser and serializer.
/// Network URLs are recorded as NetworkUrl locators and never fetched automatically.
class M3uPlaylistCodec {
  public:
    [[nodiscard]] static M3uImportSummary importM3u(std::string_view rawBytes,
                                                    const M3uImportOptions& options = {});

    [[nodiscard]] static domain::errors::Result<std::string>
    exportM3u(const std::vector<domain::media::MediaItem>& items,
              const M3uExportOptions& options = {});
};

} // namespace aurora::app::playback
