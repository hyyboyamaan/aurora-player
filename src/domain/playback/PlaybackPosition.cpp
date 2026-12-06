#include "aurora/domain/playback/PlaybackPosition.hpp"

#include <algorithm>

namespace aurora::domain::playback {

PlaybackPosition
PlaybackPosition::create(std::chrono::milliseconds position,
                         std::optional<std::chrono::milliseconds> duration) noexcept {
    const auto clampedPos = std::max(std::chrono::milliseconds{0}, position);
    std::optional<std::chrono::milliseconds> clampedDur = std::nullopt;
    if (duration.has_value()) {
        clampedDur = std::max(std::chrono::milliseconds{0}, *duration);
    }
    return PlaybackPosition{
        .position = clampedPos,
        .duration = clampedDur,
    };
}

bool PlaybackPosition::isKnownDuration() const noexcept {
    return duration.has_value() && duration->count() > 0;
}

bool PlaybackPosition::isZeroLength() const noexcept {
    return duration.has_value() && duration->count() == 0;
}

std::optional<double> PlaybackPosition::progressRatio() const noexcept {
    if (!duration.has_value() || duration->count() <= 0) {
        return std::nullopt;
    }
    if (position.count() <= 0) {
        return 0.0;
    }
    const double raw =
        static_cast<double>(position.count()) / static_cast<double>(duration->count());
    return std::clamp(raw, 0.0, 1.0);
}

double PlaybackPosition::progressRatioOrZero() const noexcept {
    return progressRatio().value_or(0.0);
}

std::optional<std::chrono::milliseconds> PlaybackPosition::remaining() const noexcept {
    if (!duration.has_value()) {
        return std::nullopt;
    }
    if (position >= *duration) {
        return std::chrono::milliseconds{0};
    }
    return *duration - position;
}

} // namespace aurora::domain::playback
