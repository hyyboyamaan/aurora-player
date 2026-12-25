#pragma once

#include <cstdint>

namespace aurora::platform {

enum class AndroidLifecycleEvent : std::uint8_t {
    Resume = 0,
    Pause = 1,
    Stop = 2,
    Destroy = 3,
    ConfigChanged = 4,
    LowMemoryRestore = 5
};

enum class OrientationPolicy : std::uint8_t { AutoRotate = 0, VideoLandscapeLock = 1 };

enum class BackgroundVideoPolicy : std::uint8_t { Pause = 0, ContinueAudioOnly = 1 };

struct SystemInsets {
    int topPx{0};
    int bottomPx{0};
    int leftPx{0};
    int rightPx{0};
};

struct AndroidLifecycleActions {
    bool shouldPausePlayback{false};
    bool shouldAutoResumePlayback{false};
    bool shouldPersistPosition{false};
    bool shouldRecreateEngine{false};
    bool immersiveBarsHidden{false};
    bool lockLandscape{false};
};

class AndroidLifecycleMapper {
  public:
    void setOrientationPolicy(OrientationPolicy policy) noexcept {
        orientationPolicy_ = policy;
    }
    void setBackgroundVideoPolicy(BackgroundVideoPolicy policy) noexcept {
        backgroundVideoPolicy_ = policy;
    }
    void setPlayingVideo(bool playing, bool hasVideo) noexcept {
        wasPlaying_ = playing;
        hasVideo_ = hasVideo;
    }
    void setImmersiveEnabled(bool enabled) noexcept {
        immersiveEnabled_ = enabled;
    }
    void setInsets(const SystemInsets& insets) noexcept {
        insets_ = insets;
    }

    [[nodiscard]] AndroidLifecycleActions onEvent(AndroidLifecycleEvent ev) noexcept;
    [[nodiscard]] const SystemInsets& insets() const noexcept {
        return insets_;
    }
    [[nodiscard]] bool pausedByLifecycle() const noexcept {
        return pausedByLifecycle_;
    }

  private:
    OrientationPolicy orientationPolicy_{OrientationPolicy::AutoRotate};
    BackgroundVideoPolicy backgroundVideoPolicy_{BackgroundVideoPolicy::Pause};
    SystemInsets insets_{};
    bool wasPlaying_{false};
    bool hasVideo_{false};
    bool immersiveEnabled_{true};
    bool pausedByLifecycle_{false};
    bool inBackground_{false};
};

} // namespace aurora::platform
