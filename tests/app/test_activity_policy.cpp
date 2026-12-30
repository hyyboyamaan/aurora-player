#include "aurora/app/AppActivityPolicy.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::app;

} // namespace

TEST_CASE("Slice 140: Battery and background activity policy gates workloads",
          "[activity_policy]") {
    AppActivityController controller;
    int notifications = 0;
    bool scanActive = false;
    bool vizActive = false;
    bool statsActive = false;

    controller.addListener([&](AppActivityState, const ActivityWorkloadPolicy& p) {
        ++notifications;
        scanActive = p.allowLibraryScans;
        vizActive = p.allowVisualization;
        statsActive = p.allowStatsPolling;
    });

    // 1. Foreground playing -> active
    controller.updateSignals(true, true, false, false);
    REQUIRE(controller.state() == AppActivityState::ForegroundPlaying);
    REQUIRE(scanActive);
    REQUIRE(vizActive);
    REQUIRE(statsActive);

    // 2. Battery saver -> pauses scans and visualization while stats/playback stay active
    controller.updateSignals(true, true, false, true);
    REQUIRE(controller.state() == AppActivityState::ForegroundPlaying);
    REQUIRE_FALSE(scanActive);
    REQUIRE_FALSE(vizActive);
    REQUIRE(statsActive);

    // 3. Background audio -> only audio remains allowed; all timers stop
    controller.updateSignals(false, true, true, false);
    REQUIRE(controller.state() == AppActivityState::BackgroundAudio);
    REQUIRE_FALSE(scanActive);
    REQUIRE_FALSE(vizActive);
    REQUIRE_FALSE(statsActive);
    REQUIRE(controller.policy().allowBackgroundAudio);

    // 4. Background idle -> everything off (zero idle wakeups)
    controller.updateSignals(false, false, false, false);
    REQUIRE(controller.state() == AppActivityState::BackgroundIdle);
    REQUIRE_FALSE(controller.policy().allowBackgroundAudio);
    REQUIRE_FALSE(controller.policy().allowUiAnimations);
    REQUIRE(notifications == 4);
}
