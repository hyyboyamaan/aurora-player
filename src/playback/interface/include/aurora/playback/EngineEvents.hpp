#pragma once

#include "aurora/domain/playback/ChapterInfo.hpp"
#include "aurora/domain/playback/PlaybackError.hpp"
#include "aurora/domain/playback/PlaybackPosition.hpp"
#include "aurora/domain/playback/PlaybackState.hpp"
#include "aurora/domain/playback/TrackInfo.hpp"
#include "aurora/playback/EngineTypes.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace aurora::playback {

enum class EndOfFileReason : std::uint8_t {
    Natural = 0,
    Stopped = 1,
    Error = 2,
    Redirect = 3,
};

namespace events {

struct StateChanged {
    domain::playback::PlaybackState previous{domain::playback::PlaybackState::Idle};
    domain::playback::PlaybackState current{domain::playback::PlaybackState::Idle};
};

struct PositionChanged {
    domain::playback::PlaybackPosition position{};
};

struct DurationChanged {
    std::optional<std::chrono::milliseconds> duration{};
};

struct TracksChanged {
    std::vector<domain::playback::TrackInfo> tracks{};
};

struct ChaptersChanged {
    std::vector<domain::playback::ChapterInfo> chapters{};
};

struct EndOfFile {
    EndOfFileReason reason{EndOfFileReason::Natural};
};

struct Error {
    domain::playback::PlaybackError error{};
};

struct PropertyChanged {
    std::string name{};
    PropertyValue value{false};
};

struct BufferingChanged {
    bool buffering{false};
    std::optional<double> percentage{};
};

} // namespace events

using EngineEvent =
    std::variant<events::StateChanged, events::PositionChanged, events::DurationChanged,
                 events::TracksChanged, events::ChaptersChanged, events::EndOfFile, events::Error,
                 events::PropertyChanged, events::BufferingChanged>;

class IEngineEventListener {
  public:
    virtual ~IEngineEventListener() = default;
    virtual void onEngineEvent(const EngineEvent& event) = 0;
};

using SubscriptionId = std::uint64_t;

} // namespace aurora::playback
