#include "aurora/app/SleepTimer.hpp"

#include <algorithm>

namespace aurora::app {

SleepTimerController::SleepTimerController(IPowerActions* powerActions)
    : powerActions_(powerActions) {}

void SleepTimerController::startAfterMinutes(std::uint32_t minutes, std::uint64_t nowMs,
                                             int currentVolumePercent, SleepEndAction endAction,
                                             OptionalPowerAction powerAction,
                                             std::uint64_t fadeMs) {
    mode_ = SleepTimerMode::AfterMinutes;
    endAction_ = endAction;
    powerAction_ = powerAction;
    deadlineMs_ = nowMs + static_cast<std::uint64_t>(minutes) * 60'000ULL;
    fadeMs_ = fadeMs;
    savedVolumePercent_ = std::clamp(currentVolumePercent, 0, 150);
}

void SleepTimerController::startItemCount(SleepTimerMode mode, std::uint32_t itemCount,
                                          int currentVolumePercent, SleepEndAction endAction) {
    mode_ = mode;
    endAction_ = endAction;
    powerAction_ = OptionalPowerAction::None;
    remainingItems_ = itemCount;
    savedVolumePercent_ = std::clamp(currentVolumePercent, 0, 150);
}

void SleepTimerController::cancel() {
    mode_ = SleepTimerMode::Off;
    remainingItems_ = 0;
    deadlineMs_ = 0;
}

std::uint64_t SleepTimerController::remainingMs(std::uint64_t nowMs) const noexcept {
    if (mode_ != SleepTimerMode::AfterMinutes || nowMs >= deadlineMs_) {
        return 0;
    }
    return deadlineMs_ - nowMs;
}

SleepTimerTickResult SleepTimerController::tick(std::uint64_t nowMs) {
    SleepTimerTickResult res;
    res.targetVolumePercent = savedVolumePercent_;
    if (mode_ != SleepTimerMode::AfterMinutes) {
        return res;
    }

    const std::uint64_t rem = remainingMs(nowMs);
    if (rem > 0) {
        if (fadeMs_ > 0 && rem <= fadeMs_) {
            res.targetVolumePercent =
                static_cast<int>((static_cast<std::uint64_t>(savedVolumePercent_) * rem) / fadeMs_);
        }
        return res;
    }

    res.triggered = true;
    res.endAction = endAction_;
    res.targetVolumePercent = savedVolumePercent_;
    res.volumeRestored = true;
    if (powerActionsEnabled_ && powerActions_ != nullptr &&
        powerAction_ != OptionalPowerAction::None) {
        if (powerActions_->executePowerAction(powerAction_)) {
            res.executedPowerAction = powerAction_;
        }
    }
    cancel();
    return res;
}

SleepTimerTickResult SleepTimerController::onItemEnded(bool queueEmpty) {
    SleepTimerTickResult res;
    res.targetVolumePercent = savedVolumePercent_;
    if (mode_ == SleepTimerMode::EndOfItem) {
        res.triggered = true;
    } else if (mode_ == SleepTimerMode::EndOfQueue && queueEmpty) {
        res.triggered = true;
    } else if (mode_ == SleepTimerMode::AfterNItems) {
        if (remainingItems_ > 0) {
            --remainingItems_;
        }
        if (remainingItems_ == 0) {
            res.triggered = true;
        }
    }
    if (res.triggered) {
        res.endAction = endAction_;
        res.volumeRestored = true;
        cancel();
    }
    return res;
}

} // namespace aurora::app
