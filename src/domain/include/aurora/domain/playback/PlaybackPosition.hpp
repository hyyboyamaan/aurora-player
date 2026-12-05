#pragma once

#include <chrono>
#include <optional>

namespace aurora::domain::playback {

struct PlaybackPosition {
    std::chrono::milliseconds position{0};
    std::optional<std::chrono::milliseconds> duration{std::nullopt};

    [[nodiscard]] static PlaybackPosition create(
        std::chrono::milliseconds position,
        std::optional<std::chrono::milliseconds> duration = std::nullopt
    ) noexcept;

    [[nodiscard]] bool isKnownDuration() const noexcept;
    [[nodiscard]] bool isZeroLength() const noexcept;

    /// Returns progress in [0.0, 1.0], or std::nullopt when duration is unknown or <= 0.
    [[nodiscard]] std::optional<double> progressRatio() const noexcept;

    /// Safe UI helper: returns 0.0 when duration is unknown or <= 0 (never divides by zero).
    [[nodiscard]] double progressRatioOrZero() const noexcept;

    [[nodiscard]] std::optional<std::chrono::milliseconds> remaining() const noexcept;

    bool operator==(const PlaybackPosition&) const = default;
};

} // namespace aurora::domain::playback
