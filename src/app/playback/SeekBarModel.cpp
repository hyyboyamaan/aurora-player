#include "aurora/app/playback/SeekBarModel.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace aurora::app::playback {

std::string formatMediaTime(std::chrono::milliseconds ms) {
    const std::int64_t safeMs = std::max<std::int64_t>(0, ms.count());
    const std::int64_t totalSeconds = safeMs / 1000;
    const std::int64_t hours = totalSeconds / 3600;
    const std::int64_t minutes = (totalSeconds % 3600) / 60;
    const std::int64_t seconds = totalSeconds % 60;

    std::ostringstream oss;
    if (hours > 0) {
        oss << hours << ":" << std::setw(2) << std::setfill('0') << minutes << ":"
            << std::setw(2) << std::setfill('0') << seconds;
    } else {
        oss << std::setw(2) << std::setfill('0') << minutes << ":" << std::setw(2)
            << std::setfill('0') << seconds;
    }
    return oss.str();
}

std::string formatMediaTimeSeconds(double seconds) {
    if (!std::isfinite(seconds) || seconds <= 0.0) {
        return "00:00";
    }
    const double clamped = std::min(seconds, 3.6e9); // guard overflow (~1M hours)
    return formatMediaTime(
        std::chrono::milliseconds{static_cast<std::int64_t>(clamped * 1000.0)}
    );
}

SeekBarModel::SeekBarModel(const IClock* clock, std::int64_t throttleIntervalMs) noexcept
    : clock_(clock), throttleIntervalMs_(std::max<std::int64_t>(0, throttleIntervalMs)) {}

void SeekBarModel::onEnginePositionChanged(
    const domain::playback::PlaybackPosition& pos
) noexcept {
    if (dragging_) {
        // Suppress engine updates while user is dragging the scrubber
        position_.duration = pos.duration;
        return;
    }
    position_ = pos;
}

std::chrono::milliseconds SeekBarModel::ratioToPosition(double normalized01) const noexcept {
    if (!std::isfinite(normalized01) || !position_.isKnownDuration()) {
        return std::chrono::milliseconds{0};
    }
    const double clamped = std::clamp(normalized01, 0.0, 1.0);
    const double ms = clamped * static_cast<double>(position_.duration->count());
    return std::chrono::milliseconds{static_cast<std::int64_t>(ms)};
}

void SeekBarModel::beginScrub(double normalized01) noexcept {
    dragging_ = true;
    scrubPosition_ = ratioToPosition(normalized01);
}

std::optional<PlaybackSeekTarget> SeekBarModel::updateScrub(double normalized01) noexcept {
    if (!dragging_) {
        beginScrub(normalized01);
    } else {
        scrubPosition_ = ratioToPosition(normalized01);
    }
    if (!seekable_ || !position_.isKnownDuration()) {
        return std::nullopt;
    }
    const std::int64_t now = (clock_ != nullptr) ? clock_->steadyNowMs() : 0;
    if (now - lastThrottledSeekMs_ < throttleIntervalMs_) {
        return std::nullopt;
    }
    lastThrottledSeekMs_ = now;
    return PlaybackSeekTarget{
        .relative = false,
        .exact = false,
        .offset = scrubPosition_,
    };
}

PlaybackSeekTarget SeekBarModel::endScrub(double normalized01) noexcept {
    scrubPosition_ = ratioToPosition(normalized01);
    dragging_ = false;
    position_.position = scrubPosition_;
    return PlaybackSeekTarget{
        .relative = false,
        .exact = true,
        .offset = scrubPosition_,
    };
}

double SeekBarModel::normalizedPosition() const noexcept {
    if (!position_.isKnownDuration()) {
        return 0.0;
    }
    const auto activePos = dragging_ ? scrubPosition_ : position_.position;
    const double ratio =
        static_cast<double>(activePos.count()) / static_cast<double>(position_.duration->count());
    return std::clamp(ratio, 0.0, 1.0);
}

std::chrono::milliseconds SeekBarModel::displayedPosition() const noexcept {
    return dragging_ ? scrubPosition_ : position_.position;
}

std::string SeekBarModel::currentTimeText() const {
    return formatMediaTime(displayedPosition());
}

std::string SeekBarModel::totalTimeText() const {
    if (!position_.duration.has_value()) {
        return "--:--";
    }
    return formatMediaTime(*position_.duration);
}

} // namespace aurora::app::playback
