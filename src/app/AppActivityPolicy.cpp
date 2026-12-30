#include "aurora/app/AppActivityPolicy.hpp"

#include <utility>

namespace aurora::app {

AppActivityState AppActivityController::computeState(bool foreground, bool playing,
                                                     bool audioOnly) noexcept {
    if (foreground) {
        return playing ? AppActivityState::ForegroundPlaying : AppActivityState::ForegroundIdle;
    }
    if (playing && audioOnly) {
        return AppActivityState::BackgroundAudio;
    }
    return AppActivityState::BackgroundIdle;
}

ActivityWorkloadPolicy AppActivityController::computePolicy(AppActivityState state,
                                                            bool batterySaver) noexcept {
    ActivityWorkloadPolicy p;
    switch (state) {
    case AppActivityState::ForegroundPlaying:
        p.allowLibraryScans = !batterySaver;
        p.allowThumbnailing = !batterySaver;
        p.allowVisualization = !batterySaver;
        p.allowStatsPolling = true;
        p.allowUiAnimations = !batterySaver;
        p.allowBackgroundAudio = true;
        break;
    case AppActivityState::ForegroundIdle:
        p.allowLibraryScans = !batterySaver;
        p.allowThumbnailing = !batterySaver;
        p.allowVisualization = false;
        p.allowStatsPolling = false;
        p.allowUiAnimations = !batterySaver;
        p.allowBackgroundAudio = false;
        break;
    case AppActivityState::BackgroundAudio:
        p.allowLibraryScans = false;
        p.allowThumbnailing = false;
        p.allowVisualization = false;
        p.allowStatsPolling = false;
        p.allowUiAnimations = false;
        p.allowBackgroundAudio = true;
        break;
    case AppActivityState::BackgroundIdle:
        break;
    }
    return p;
}

void AppActivityController::updateSignals(bool foreground, bool playing, bool audioOnly,
                                          bool batterySaver) {
    foreground_ = foreground;
    playing_ = playing;
    audioOnly_ = audioOnly;
    batterySaver_ = batterySaver;

    const AppActivityState nextState = computeState(foreground_, playing_, audioOnly_);
    const ActivityWorkloadPolicy nextPolicy = computePolicy(nextState, batterySaver_);
    if (nextState == state_ && nextPolicy == policy_) {
        return;
    }
    state_ = nextState;
    policy_ = nextPolicy;
    for (const auto& listener : listeners_) {
        if (listener) {
            listener(state_, policy_);
        }
    }
}

void AppActivityController::addListener(Listener listener) {
    listeners_.push_back(std::move(listener));
}

} // namespace aurora::app
