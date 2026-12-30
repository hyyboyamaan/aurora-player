#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace aurora::app {

enum class SleepTimerMode {
    Off,
    AfterMinutes,
    EndOfItem,
    EndOfQueue,
    AfterNItems,
};

enum class SleepEndAction {
    Stop,
    Pause,
    QuitApp,
};

enum class OptionalPowerAction {
    None,
    SystemSleep,
    Hibernate,
    Shutdown,
};

class IPowerActions {
  public:
    virtual ~IPowerActions() = default;
    virtual bool executePowerAction(OptionalPowerAction action) = 0;
};

struct SleepTimerTickResult final {
    bool triggered{false};
    int targetVolumePercent{100};
    bool volumeRestored{false};
    SleepEndAction endAction{SleepEndAction::Stop};
    OptionalPowerAction executedPowerAction{OptionalPowerAction::None};
};

class SleepTimerController final {
  public:
    explicit SleepTimerController(IPowerActions* powerActions = nullptr);

    void setPowerActionsEnabled(bool enabled) noexcept {
        powerActionsEnabled_ = enabled;
    }
    [[nodiscard]] bool powerActionsEnabled() const noexcept {
        return powerActionsEnabled_;
    }

    void startAfterMinutes(std::uint32_t minutes, std::uint64_t nowMs, int currentVolumePercent,
                           SleepEndAction endAction = SleepEndAction::Stop,
                           OptionalPowerAction powerAction = OptionalPowerAction::None,
                           std::uint64_t fadeMs = 5000);

    void startItemCount(SleepTimerMode mode, std::uint32_t itemCount, int currentVolumePercent,
                        SleepEndAction endAction = SleepEndAction::Stop);

    void cancel();

    [[nodiscard]] SleepTimerMode mode() const noexcept {
        return mode_;
    }
    [[nodiscard]] bool isActive() const noexcept {
        return mode_ != SleepTimerMode::Off;
    }
    [[nodiscard]] std::uint64_t remainingMs(std::uint64_t nowMs) const noexcept;
    [[nodiscard]] std::uint32_t remainingItems() const noexcept {
        return remainingItems_;
    }

    [[nodiscard]] SleepTimerTickResult tick(std::uint64_t nowMs);
    [[nodiscard]] SleepTimerTickResult onItemEnded(bool queueEmpty);

  private:
    IPowerActions* powerActions_{nullptr};
    bool powerActionsEnabled_{false};
    SleepTimerMode mode_{SleepTimerMode::Off};
    SleepEndAction endAction_{SleepEndAction::Stop};
    OptionalPowerAction powerAction_{OptionalPowerAction::None};
    std::uint64_t deadlineMs_{0};
    std::uint64_t fadeMs_{5000};
    std::uint32_t remainingItems_{0};
    int savedVolumePercent_{100};
};

} // namespace aurora::app
