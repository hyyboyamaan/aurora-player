#pragma once

#include <cstdint>

namespace aurora::platform {

enum class AudioFocusEvent : std::uint8_t {
    Gain = 0,
    Loss = 1,
    LossTransient = 2,
    LossTransientCanDuck = 3,
    BecomingNoisy = 4
};

struct AudioFocusDecision {
    bool pausePlayback{false};
    bool resumePlayback{false};
    bool duckVolume{false};
    bool restoreVolume{false};
    double volumeMultiplier{1.0};
};

class AudioFocusMapper {
  public:
    static constexpr double kDuckMultiplier = 0.25;

    void setPlaybackActive(bool playing) noexcept {
        isPlaying_ = playing;
    }
    void onUserManualPause() noexcept {
        isPlaying_ = false;
        userManualPause_ = true;
        pausedByFocus_ = false;
    }
    void onUserManualPlay() noexcept {
        isPlaying_ = true;
        userManualPause_ = false;
        pausedByFocus_ = false;
    }

    [[nodiscard]] AudioFocusDecision onFocusEvent(AudioFocusEvent ev) noexcept;
    [[nodiscard]] bool pausedByFocus() const noexcept {
        return pausedByFocus_;
    }
    [[nodiscard]] bool isDucked() const noexcept {
        return ducked_;
    }

  private:
    bool isPlaying_{false};
    bool pausedByFocus_{false};
    bool userManualPause_{false};
    bool ducked_{false};
};

} // namespace aurora::platform
