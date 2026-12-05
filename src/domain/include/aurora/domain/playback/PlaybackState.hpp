#pragma once

#include <cstdint>
#include <string_view>

namespace aurora::domain::playback {

enum class PlaybackState : std::uint8_t {
    Idle = 0,
    Loading = 1,
    Playing = 2,
    Paused = 3,
    Buffering = 4,
    Ended = 5,
    Error = 6,
};

[[nodiscard]] constexpr std::string_view toString(PlaybackState state) noexcept {
    switch (state) {
    case PlaybackState::Idle:
        return "Idle";
    case PlaybackState::Loading:
        return "Loading";
    case PlaybackState::Playing:
        return "Playing";
    case PlaybackState::Paused:
        return "Paused";
    case PlaybackState::Buffering:
        return "Buffering";
    case PlaybackState::Ended:
        return "Ended";
    case PlaybackState::Error:
        return "Error";
    }
    return "Idle";
}

} // namespace aurora::domain::playback
