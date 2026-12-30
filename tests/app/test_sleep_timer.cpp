#include "aurora/app/SleepTimer.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::app;

class FakePowerActions final : public IPowerActions {
  public:
    bool executePowerAction(OptionalPowerAction action) override {
        lastAction = action;
        ++calls;
        return true;
    }

    OptionalPowerAction lastAction{OptionalPowerAction::None};
    int calls{0};
};

} // namespace

TEST_CASE("Slice 174: Sleep timer modes, fade ramp, volume restore, and power-action guard",
          "[sleep_timer]") {
    FakePowerActions power;
    SleepTimerController timer(&power);
    REQUIRE_FALSE(timer.powerActionsEnabled());

    // 1. AfterMinutes with 5s fade ramp and power-action disabled by default
    timer.startAfterMinutes(1, 10'000, 80, SleepEndAction::Pause, OptionalPowerAction::SystemSleep,
                            5'000);
    REQUIRE(timer.isActive());

    // 2.5s before deadline -> volume ramps down to ~40%
    auto midFade = timer.tick(67'500);
    REQUIRE_FALSE(midFade.triggered);
    REQUIRE(midFade.targetVolumePercent == 40);

    // At deadline -> triggers, restores volume to 80%, does NOT invoke power action
    auto fired = timer.tick(70'000);
    REQUIRE(fired.triggered);
    REQUIRE(fired.volumeRestored);
    REQUIRE(fired.targetVolumePercent == 80);
    REQUIRE(fired.endAction == SleepEndAction::Pause);
    REQUIRE(power.calls == 0);

    // 2. Power action executes only when explicitly enabled
    timer.setPowerActionsEnabled(true);
    timer.startAfterMinutes(1, 100'000, 60, SleepEndAction::Stop, OptionalPowerAction::SystemSleep,
                            5'000);
    auto firedPower = timer.tick(160'000);
    REQUIRE(firedPower.triggered);
    REQUIRE(power.calls == 1);
    REQUIRE(power.lastAction == OptionalPowerAction::SystemSleep);

    // 3. EndOfItem & AfterNItems
    timer.startItemCount(SleepTimerMode::AfterNItems, 2, 70, SleepEndAction::Stop);
    REQUIRE_FALSE(timer.onItemEnded(false).triggered);
    REQUIRE(timer.onItemEnded(false).triggered);
}
