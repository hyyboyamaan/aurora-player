#include "aurora/app/WindowModeModel.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::app;

} // namespace

TEST_CASE("Slice 164: Desktop window modes, per-mode geometry, and render counters",
          "[window_modes]") {
    WindowModeModel model;
    REQUIRE(model.mode() == DesktopWindowMode::Normal);
    REQUIRE_FALSE(model.alwaysOnTop());
    REQUIRE_FALSE(model.renderCounters().hasLeak());

    // Custom normal and mini-player geometries persist independently
    REQUIRE(model.updateGeometryForMode(DesktopWindowMode::Normal, {50, 50, 1600, 900}));
    REQUIRE(model.updateGeometryForMode(DesktopWindowMode::MiniPlayer, {20, 20, 400, 225}));
    REQUIRE_FALSE(model.updateGeometryForMode(DesktopWindowMode::MiniPlayer, {0, 0, 50, 50}));

    // Switch to MiniPlayer preserving playback position and zero render leaks
    model.setMode(DesktopWindowMode::MiniPlayer, 45'000);
    REQUIRE(model.activeGeometry() == (WindowGeometryRect{20, 20, 400, 225}));
    REQUIRE(model.renderCounters().preservedPositionMs == 45'000);
    REQUIRE_FALSE(model.renderCounters().hasLeak());

    model.setAlwaysOnTop(true, 46'000);
    REQUIRE(model.alwaysOnTop());
    REQUIRE_FALSE(model.renderCounters().hasLeak());

    model.setMode(DesktopWindowMode::Normal, 47'000);
    REQUIRE(model.activeGeometry() == (WindowGeometryRect{50, 50, 1600, 900}));
    REQUIRE_FALSE(model.renderCounters().hasLeak());

    REQUIRE(WindowModeModel::platformAlwaysOnTopNote("wayland").find("Wayland") !=
            std::string::npos);
}
