#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/playlist/Playlist.hpp"

#include <string>
#include <string_view>

namespace aurora::domain::playlist {

[[nodiscard]] errors::Result<std::string> serializePlaylistToJson(const Playlist& playlist);
[[nodiscard]] errors::Result<Playlist> deserializePlaylistFromJson(std::string_view json);

} // namespace aurora::domain::playlist
