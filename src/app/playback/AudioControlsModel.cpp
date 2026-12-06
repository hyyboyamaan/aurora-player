#include "aurora/app/playback/AudioControlsModel.hpp"

#include <cmath>

namespace aurora::app::playback {

using namespace aurora::domain::errors;
using namespace aurora::domain::playback;

AudioControlsModel::AudioControlsModel(const IClock* clock,
                                       std::int64_t debounceIntervalMs) noexcept
    : clock_(clock), debounceIntervalMs_(debounceIntervalMs < 0 ? 0 : debounceIntervalMs) {}

void AudioControlsModel::syncFromService(const PlaybackService& service) noexcept {
    volume01_ = service.volume();
    muted_ = service.isMuted();
    speed_ = service.speed();
    softBoostEnabled_ = service.softBoostEnabled();
    pitchCorrectionSupported_ = service.isPitchCorrectionSupported();
    pitchCorrectionEnabled_ = pitchCorrectionSupported_ && service.pitchCorrectionEnabled();
}

Result<void> AudioControlsModel::onVolumeSliderMoved(double volume01, PlaybackService& service) {
    const double maxCeil = softBoostEnabled_ ? PlaybackService::kMaxSoftBoostVolume01
                                             : PlaybackService::kMaxStandardVolume01;
    if (!std::isfinite(volume01) || volume01 < PlaybackService::kMinVolume01 ||
        volume01 > maxCeil) {
        return service.setVolume(volume01);
    }

    volume01_ = volume01;
    const std::int64_t nowMs = clock_ != nullptr ? clock_->steadyNowMs() : 0;
    if (clock_ == nullptr || (nowMs - lastVolumeDispatchMs_) >= debounceIntervalMs_) {
        pendingVolume_.reset();
        lastVolumeDispatchMs_ = nowMs;
        return service.setVolume(volume01);
    }
    pendingVolume_ = volume01;
    return Result<void>::ok();
}

Result<void> AudioControlsModel::commitVolumeSlider(double volume01, PlaybackService& service) {
    const double maxCeil = softBoostEnabled_ ? PlaybackService::kMaxSoftBoostVolume01
                                             : PlaybackService::kMaxStandardVolume01;
    if (!std::isfinite(volume01) || volume01 < PlaybackService::kMinVolume01 ||
        volume01 > maxCeil) {
        return service.setVolume(volume01);
    }
    volume01_ = volume01;
    pendingVolume_.reset();
    lastVolumeDispatchMs_ = clock_ != nullptr ? clock_->steadyNowMs() : 0;
    return service.setVolume(volume01);
}

Result<void> AudioControlsModel::onSpeedSliderMoved(double speed, PlaybackService& service) {
    if (!std::isfinite(speed) || speed < PlaybackService::kMinSpeed ||
        speed > PlaybackService::kMaxSpeed) {
        return service.setSpeed(speed);
    }

    speed_ = speed;
    const std::int64_t nowMs = clock_ != nullptr ? clock_->steadyNowMs() : 0;
    if (clock_ == nullptr || (nowMs - lastSpeedDispatchMs_) >= debounceIntervalMs_) {
        pendingSpeed_.reset();
        lastSpeedDispatchMs_ = nowMs;
        return service.setSpeed(speed);
    }
    pendingSpeed_ = speed;
    return Result<void>::ok();
}

Result<void> AudioControlsModel::commitSpeedSlider(double speed, PlaybackService& service) {
    if (!std::isfinite(speed) || speed < PlaybackService::kMinSpeed ||
        speed > PlaybackService::kMaxSpeed) {
        return service.setSpeed(speed);
    }
    speed_ = speed;
    pendingSpeed_.reset();
    lastSpeedDispatchMs_ = clock_ != nullptr ? clock_->steadyNowMs() : 0;
    return service.setSpeed(speed);
}

Result<void> AudioControlsModel::flushPending(PlaybackService& service) {
    if (pendingVolume_.has_value()) {
        const double vol = *pendingVolume_;
        pendingVolume_.reset();
        lastVolumeDispatchMs_ = clock_ != nullptr ? clock_->steadyNowMs() : 0;
        const auto res = service.setVolume(vol);
        if (res.isErr()) {
            return res;
        }
    }
    if (pendingSpeed_.has_value()) {
        const double spd = *pendingSpeed_;
        pendingSpeed_.reset();
        lastSpeedDispatchMs_ = clock_ != nullptr ? clock_->steadyNowMs() : 0;
        const auto res = service.setSpeed(spd);
        if (res.isErr()) {
            return res;
        }
    }
    return Result<void>::ok();
}

void AudioControlsModel::onPlaybackVolumeChanged(double volume01) {
    if (!pendingVolume_.has_value() && std::isfinite(volume01)) {
        volume01_ = volume01;
    }
}

void AudioControlsModel::onPlaybackMuteChanged(bool muted) {
    muted_ = muted;
}

void AudioControlsModel::onPlaybackSpeedChanged(double speed) {
    if (!pendingSpeed_.has_value() && std::isfinite(speed)) {
        speed_ = speed;
    }
}

void AudioControlsModel::onPlaybackPitchCorrectionChanged(bool enabled) {
    pitchCorrectionEnabled_ = pitchCorrectionSupported_ && enabled;
}

void AudioControlsModel::onCapabilitiesChanged(PlaybackCapabilities caps) noexcept {
    pitchCorrectionSupported_ = caps.has(PlaybackCapability::PitchCorrection);
    if (!pitchCorrectionSupported_) {
        pitchCorrectionEnabled_ = false;
    }
}

} // namespace aurora::app::playback
