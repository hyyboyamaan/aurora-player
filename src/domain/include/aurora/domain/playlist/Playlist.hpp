#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/media/MediaItem.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace aurora::domain::playlist {

struct PlaylistLimits {
    static constexpr std::size_t kMaxEntries = 10000;
    static constexpr std::size_t kMaxIdLength = 256;
    static constexpr std::size_t kMaxNameLength = 512;
    static constexpr std::size_t kMaxLocatorLength = 4096;
    static constexpr std::size_t kMaxTitleLength = 1024;
    static constexpr std::size_t kMaxJsonBytes = 8U * 1024U * 1024U;
    static constexpr std::size_t kMaxJsonDepth = 32;
};

struct PlaylistEntry {
    media::MediaItem item;

    bool operator==(const PlaylistEntry&) const = default;
};

struct Playlist {
    static constexpr std::uint32_t kCurrentSchemaVersion = 1;

    std::string id{};
    std::string name{};
    std::vector<PlaylistEntry> entries{};
    std::int64_t createdAtEpochMs{0};
    std::int64_t modifiedAtEpochMs{0};

    [[nodiscard]] static errors::Result<Playlist> create(Playlist candidate);

    bool operator==(const Playlist&) const = default;
};

} // namespace aurora::domain::playlist
