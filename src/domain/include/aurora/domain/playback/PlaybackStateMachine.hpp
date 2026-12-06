#pragma once

#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/playback/PlaybackState.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace aurora::domain::playback {

enum class PlaybackEvent : std::uint8_t {
    LoadRequested = 0,
    Loaded = 1,
    PlayRequested = 2,
    PauseRequested = 3,
    BufferingStarted = 4,
    BufferingEnded = 5,
    EndReached = 6,
    ErrorRaised = 7,
    StopRequested = 8,
    Reset = 9,
};

[[nodiscard]] constexpr std::string_view toString(PlaybackEvent event) noexcept {
    switch (event) {
    case PlaybackEvent::LoadRequested:
        return "LoadRequested";
    case PlaybackEvent::Loaded:
        return "Loaded";
    case PlaybackEvent::PlayRequested:
        return "PlayRequested";
    case PlaybackEvent::PauseRequested:
        return "PauseRequested";
    case PlaybackEvent::BufferingStarted:
        return "BufferingStarted";
    case PlaybackEvent::BufferingEnded:
        return "BufferingEnded";
    case PlaybackEvent::EndReached:
        return "EndReached";
    case PlaybackEvent::ErrorRaised:
        return "ErrorRaised";
    case PlaybackEvent::StopRequested:
        return "StopRequested";
    case PlaybackEvent::Reset:
        return "Reset";
    }
    return "Reset";
}

struct Transition {
    PlaybackState from{PlaybackState::Idle};
    PlaybackEvent event{PlaybackEvent::Reset};
    PlaybackState to{PlaybackState::Idle};

    bool operator==(const Transition&) const = default;
};

struct TransitionRule {
    PlaybackState from;
    PlaybackEvent event;
    std::optional<PlaybackState> to;
};

class PlaybackStateMachine {
  public:
    static constexpr std::size_t kStateCount = 7;
    static constexpr std::size_t kEventCount = 10;
    static constexpr std::size_t kTableSize = kStateCount * kEventCount;

    [[nodiscard]] static errors::Result<Transition> transition(PlaybackState current,
                                                               PlaybackEvent event) noexcept;

    [[nodiscard]] static const std::array<TransitionRule, kTableSize>& table() noexcept;
};

} // namespace aurora::domain::playback
