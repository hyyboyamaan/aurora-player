#pragma once

#include <cstdint>

namespace aurora::platform {

struct PipRequestState {
    int androidApiLevel{35};
    bool deviceSupportsPip{true};
    bool isPlayingVideo{false};
    bool autoEnterOnHomeEnabled{true};
    int videoWidth{1920};
    int videoHeight{1080};
};

struct PipDecision {
    bool pipAvailable{false};
    bool enterPip{false};
    bool hideChrome{false};
    bool stopPlaybackOnDismiss{false};
    bool expandToApp{false};
    int aspectNum{16};
    int aspectDen{9};
};

class AndroidPipController {
  public:
    [[nodiscard]] static PipDecision evaluateUserLeaveHint(const PipRequestState& state) noexcept;
    [[nodiscard]] PipDecision onPipModeChanged(bool inPip, bool isFinishing) noexcept;
    [[nodiscard]] bool isInPip() const noexcept {
        return inPip_;
    }

  private:
    bool inPip_{false};
};

} // namespace aurora::platform
