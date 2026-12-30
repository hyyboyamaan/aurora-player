#pragma once

#include "aurora/domain/logging/ILogger.hpp"
#include "aurora/playback/EngineEvents.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace aurora::playback::mpv {

enum class MpvRawEventType : std::uint8_t {
    Unknown = 0,
    StartFile = 1,
    FileLoaded = 2,
    PlaybackRestart = 3,
    EndFile = 4,
    PropertyChange = 5,
    LogMessage = 6,
    ClientMessage = 7,
};

enum class MpvEndFileReason : std::uint8_t {
    Unknown = 0,
    Eof = 1,
    Stop = 2,
    Quit = 3,
    Error = 4,
    Redirect = 5,
};

enum class MpvEndFileErrorKind : std::uint8_t {
    None = 0,
    UnsupportedFormat = 1,
    NotFound = 2,
    PermissionDenied = 3,
    Network = 4,
    DecodeFailure = 5,
    Generic = 6,
};

/// Internal POD snapshot of a libmpv event so mapping is 100% unit-testable
/// without linking a live libmpv handle.
struct MpvEventSnapshot {
    MpvRawEventType type{MpvRawEventType::Unknown};
    MpvEndFileReason endFileReason{MpvEndFileReason::Unknown};
    MpvEndFileErrorKind endFileErrorKind{MpvEndFileErrorKind::None};
    int mpvErrorCode{0};
    std::string errorDetail{};
    std::string propertyName{};
    std::optional<PropertyValue> propertyValue{};
    std::optional<std::vector<domain::playback::TrackInfo>> tracks{};
    std::optional<std::vector<domain::playback::ChapterInfo>> chapters{};
    std::string logPrefix{};
    std::string logText{};
    std::vector<std::string> clientArgs{};
};

struct MpvMapperContext {
    domain::playback::PlaybackState currentState{domain::playback::PlaybackState::Idle};
    std::optional<std::chrono::milliseconds> knownDuration{};
};

/// Pure translation function from MpvEventSnapshot to closed domain EngineEvents.
/// Malformed or unknown events are ignored safely with a debug log.
[[nodiscard]] std::vector<EngineEvent> mapMpvEvent(const MpvEventSnapshot& ev,
                                                   const MpvMapperContext& ctx,
                                                   domain::logging::ILogger& logger);

} // namespace aurora::playback::mpv
