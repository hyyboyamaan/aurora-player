#include "aurora/platform/PowerInhibitor.hpp"

#include <cassert>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace aurora::platform {
namespace {

#ifdef _WIN32
class WindowsPowerInhibitor final : public IPowerInhibitor {
  public:
    ~WindowsPowerInhibitor() override {
        release();
    }

    bool acquire(const std::string& /*reason*/) override {
        const EXECUTION_STATE prev =
            SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
        if (prev == 0) {
            return false;
        }
        held_ = true;
        return true;
    }

    void release() noexcept override {
        if (held_) {
            (void)SetThreadExecutionState(ES_CONTINUOUS);
            held_ = false;
        }
    }

  private:
    bool held_{false};
};
#else
class FallbackPowerInhibitor final : public IPowerInhibitor {
  public:
    ~FallbackPowerInhibitor() override {
        release();
    }

    bool acquire(const std::string& /*reason*/) override {
        held_ = true;
        return true;
    }

    void release() noexcept override {
        held_ = false;
    }

  private:
    bool held_{false};
};
#endif

} // namespace

PowerInhibitionController::PowerInhibitionController(IPowerInhibitor& inhibitor,
                                                     PowerInhibitPolicy policy)
    : inhibitor_(inhibitor), policy_(policy) {}

PowerInhibitionController::~PowerInhibitionController() {
    releaseAll();
    assert(activeRefCount() == 0 && !osHeld_);
}

void PowerInhibitionController::updatePlaybackState(PowerPlaybackState state, bool hasVideo) {
    lastState_ = state;
    lastHasVideo_ = hasVideo;
    const bool shouldInhibit = policy_.enabled && state == PowerPlaybackState::Playing &&
                               (hasVideo || policy_.inhibitForAudioOnly);
    playbackHeld_ = shouldInhibit;
    syncOsState();
}

void PowerInhibitionController::setPolicy(PowerInhibitPolicy policy) {
    policy_ = policy;
    updatePlaybackState(lastState_, lastHasVideo_);
}

void PowerInhibitionController::acquireManualRef() {
    if (!policy_.enabled) {
        return;
    }
    ++manualRefCount_;
    syncOsState();
}

void PowerInhibitionController::releaseManualRef() {
    if (manualRefCount_ > 0) {
        --manualRefCount_;
    }
    syncOsState();
}

void PowerInhibitionController::releaseAll() noexcept {
    playbackHeld_ = false;
    manualRefCount_ = 0;
    if (osHeld_) {
        inhibitor_.release();
        osHeld_ = false;
    }
}

void PowerInhibitionController::syncOsState() {
    const bool needOs = policy_.enabled && activeRefCount() > 0;
    if (needOs && !osHeld_) {
        // Never block playback if the OS inhibitor fails; osHeld_ stays false.
        osHeld_ = inhibitor_.acquire("Aurora Player video playback");
    } else if (!needOs && osHeld_) {
        inhibitor_.release();
        osHeld_ = false;
    }
}

std::unique_ptr<IPowerInhibitor> createPlatformPowerInhibitor() {
#ifdef _WIN32
    return std::make_unique<WindowsPowerInhibitor>();
#else
    return std::make_unique<FallbackPowerInhibitor>();
#endif
}

} // namespace aurora::platform
