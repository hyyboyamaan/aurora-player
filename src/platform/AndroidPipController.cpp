#include "aurora/platform/AndroidPipController.hpp"

#include <algorithm>

namespace aurora::platform {

PipDecision AndroidPipController::evaluateUserLeaveHint(const PipRequestState& state) noexcept {
    PipDecision d;
    d.pipAvailable = (state.androidApiLevel >= 26) && state.deviceSupportsPip;
    if (!d.pipAvailable || !state.isPlayingVideo || !state.autoEnterOnHomeEnabled) {
        return d;
    }
    d.enterPip = true;
    d.hideChrome = true;
    if (state.videoWidth > 0 && state.videoHeight > 0) {
        // Android requires aspect ratio within [1/2.39, 2.39].
        const double ratio =
            static_cast<double>(state.videoWidth) / static_cast<double>(state.videoHeight);
        const double clamped = std::clamp(ratio, 1.0 / 2.39, 2.39);
        d.aspectDen = 1000;
        d.aspectNum = static_cast<int>(clamped * 1000.0);
    }
    return d;
}

PipDecision AndroidPipController::onPipModeChanged(bool inPip, bool isFinishing) noexcept {
    PipDecision d;
    d.pipAvailable = true;
    const bool wasInPip = inPip_;
    inPip_ = inPip;
    if (inPip) {
        d.hideChrome = true;
    } else if (wasInPip) {
        if (isFinishing) {
            d.stopPlaybackOnDismiss = true;
        } else {
            d.expandToApp = true;
        }
    }
    return d;
}

} // namespace aurora::platform
