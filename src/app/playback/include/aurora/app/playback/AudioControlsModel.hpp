#pragma once

#include "aurora/app/ISystemServices.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/playback/PlaybackCapabilities.hpp"

#include <cstdint>
#include <optional>

namespace aurora::app::playback {

/// Pure C++20 UI-facing audio controls model (volume, mute, speed, soft-boost, pitch).
/// Debounces rapid slider changes using an injected IClock, suppresses echo from
/// service/engine updates, and disables pitch-correction toggling when unsupported.
class AudioControlsModel final : public IPlaybackServiceObserver {
  public:
    explicit AudioControlsModel(const IClock* clock = nullptr,
                                std::int64_t debounceIntervalMs = 50) noexcept;

    void syncFromService(const PlaybackService& service) noexcept;

    // UI slider / toggle actions
    domain::errors::Result<void> onVolumeSliderMoved(double volume01, PlaybackService& service);
    domain::errors::Result<void> commitVolumeSlider(double volume01, PlaybackService& service);
    domain::errors::Result<void> onSpeedSliderMoved(double speed, PlaybackService& service);
    domain::errors::Result<void> commitSpeedSlider(double speed, PlaybackService& service);
    domain::errors::Result<void> flushPending(PlaybackService& service);

    // IPlaybackServiceObserver (echo-suppressed engine/service -> UI updates)
    void onPlaybackStateChanged(domain::playback::PlaybackState) override {}
    void onPlaybackPositionChanged(const domain::playback::PlaybackPosition&) override {}
    void onPlaybackError(const domain::errors::Error&) override {}
    void onPlaybackVolumeChanged(double volume01) override;
    void onPlaybackMuteChanged(bool muted) override;
    void onPlaybackSpeedChanged(double speed) override;
    void onPlaybackPitchCorrectionChanged(bool enabled) override;

    void onCapabilitiesChanged(domain::playback::PlaybackCapabilities caps) noexcept;
    void setSoftBoostEnabled(bool enabled) noexcept {
        softBoostEnabled_ = enabled;
    }

    [[nodiscard]] double volume01() const noexcept {
        return volume01_;
    }
    [[nodiscard]] double volumePercent() const noexcept {
        return volume01_ * 100.0;
    }
    [[nodiscard]] bool muted() const noexcept {
        return muted_;
    }
    [[nodiscard]] double speed() const noexcept {
        return speed_;
    }
    [[nodiscard]] bool softBoostEnabled() const noexcept {
        return softBoostEnabled_;
    }
    [[nodiscard]] bool clippingWarning() const noexcept {
        return softBoostEnabled_ && volume01_ > 1.0;
    }
    [[nodiscard]] bool pitchToggleEnabled() const noexcept {
        return pitchCorrectionSupported_;
    }
    [[nodiscard]] bool pitchCorrectionEnabled() const noexcept {
        return pitchCorrectionEnabled_;
    }
    [[nodiscard]] bool hasPendingVolume() const noexcept {
        return pendingVolume_.has_value();
    }
    [[nodiscard]] bool hasPendingSpeed() const noexcept {
        return pendingSpeed_.has_value();
    }

  private:
    const IClock* clock_;
    std::int64_t debounceIntervalMs_;
    double volume01_{1.0};
    bool muted_{false};
    double speed_{1.0};
    bool softBoostEnabled_{false};
    bool pitchCorrectionSupported_{true};
    bool pitchCorrectionEnabled_{true};
    std::optional<double> pendingVolume_{};
    std::optional<double> pendingSpeed_{};
    std::int64_t lastVolumeDispatchMs_{-1000000};
    std::int64_t lastSpeedDispatchMs_{-1000000};
};

} // namespace aurora::app::playback
