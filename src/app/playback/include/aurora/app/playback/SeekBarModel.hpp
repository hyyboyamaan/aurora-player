#pragma once

#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/ISystemServices.hpp"
#include "aurora/domain/playback/PlaybackPosition.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

namespace aurora::app::playback {

/// Formats milliseconds as "MM:SS" or "H:MM:SS" with hours rollover.
/// Negative values clamp safely to "00:00".
[[nodiscard]] std::string formatMediaTime(std::chrono::milliseconds ms);

/// Formats seconds safely, guarding against negative, NaN, and Inf values.
[[nodiscard]] std::string formatMediaTimeSeconds(double seconds);

/// Presentation-ready seek-bar model with zero-safe ratios and scrub isolation.
/// While dragging, incoming engine position updates are suppressed so the thumb
/// never fights the user; intermediate seeks are throttled and a single final
/// seek is issued on release.
class SeekBarModel final {
  public:
    explicit SeekBarModel(const IClock* clock = nullptr,
                          std::int64_t throttleIntervalMs = 100) noexcept;

    void setSeekable(bool seekable) noexcept {
        seekable_ = seekable;
    }
    [[nodiscard]] bool isSeekable() const noexcept {
        return seekable_;
    }
    [[nodiscard]] bool isDragging() const noexcept {
        return dragging_;
    }

    void onEnginePositionChanged(const domain::playback::PlaybackPosition& pos) noexcept;

    void beginScrub(double normalized01) noexcept;
    [[nodiscard]] std::optional<PlaybackSeekTarget> updateScrub(double normalized01) noexcept;
    [[nodiscard]] PlaybackSeekTarget endScrub(double normalized01) noexcept;

    [[nodiscard]] double normalizedPosition() const noexcept;
    [[nodiscard]] std::chrono::milliseconds displayedPosition() const noexcept;
    [[nodiscard]] std::string currentTimeText() const;
    [[nodiscard]] std::string totalTimeText() const;

  private:
    [[nodiscard]] std::chrono::milliseconds ratioToPosition(double normalized01) const noexcept;

    const IClock* clock_;
    std::int64_t throttleIntervalMs_;
    domain::playback::PlaybackPosition position_{};
    bool seekable_{false};
    bool dragging_{false};
    std::chrono::milliseconds scrubPosition_{0};
    std::int64_t lastThrottledSeekMs_{-1000000};
};

} // namespace aurora::app::playback
