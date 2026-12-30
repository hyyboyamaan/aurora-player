#include "aurora/app/playback/AudioOnlyController.hpp"

namespace aurora::app::playback {

void AudioOnlyController::onMediaLoaded(bool isAudioOnlyFile) {
    userOverride_ = isAudioOnlyFile;
    state_.audioOnly = isAudioOnlyFile;
    state_.renderSurfaceActive = !isAudioOnlyFile;
    state_.mpvVidProperty = isAudioOnlyFile ? "no" : "auto";
    state_.framesDrawnWhileAudioOnly = 0;
}

void AudioOnlyController::setUserAudioOnly(bool enabled, std::int64_t currentPosMs) {
    userOverride_ = enabled;
    state_.audioOnly = enabled;
    state_.renderSurfaceActive = !enabled;
    state_.mpvVidProperty = enabled ? "no" : "auto";
    state_.preservedPositionMs = currentPosMs;
    if (enabled) {
        state_.framesDrawnWhileAudioOnly = 0;
    }
}

void AudioOnlyController::onBackgroundChanged(bool inBackground, bool isAndroid,
                                              std::int64_t currentPosMs) {
    if (!isAndroid) {
        return;
    }
    if (inBackground) {
        state_.audioOnly = true;
        state_.renderSurfaceActive = false;
        state_.mpvVidProperty = "no";
        state_.preservedPositionMs = currentPosMs;
        state_.framesDrawnWhileAudioOnly = 0;
    } else if (!userOverride_) {
        state_.audioOnly = false;
        state_.renderSurfaceActive = true;
        state_.mpvVidProperty = "auto";
    }
}

void AudioOnlyController::recordFrameDrawn() noexcept {
    if (state_.audioOnly || !state_.renderSurfaceActive) {
        return;
    }
    // Normal video frame drawn.
}

} // namespace aurora::app::playback
