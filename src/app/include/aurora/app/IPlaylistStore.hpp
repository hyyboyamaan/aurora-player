#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/playlist/Playlist.hpp"

#include <string>
#include <vector>

namespace aurora::app {

struct PlaylistSummary {
    std::string id;
    std::string name;
    std::int64_t modifiedAtEpochMs{0};

    bool operator==(const PlaylistSummary&) const = default;
};

class IPlaylistStore {
public:
    virtual ~IPlaylistStore() = default;

    virtual domain::errors::Result<void> save(const domain::playlist::Playlist& playlist) = 0;
    [[nodiscard]] virtual domain::errors::Result<domain::playlist::Playlist> load(
        const std::string& playlistId
    ) const = 0;
    [[nodiscard]] virtual domain::errors::Result<std::vector<PlaylistSummary>> list() const = 0;
    virtual domain::errors::Result<void> remove(const std::string& playlistId) = 0;
};

} // namespace aurora::app
