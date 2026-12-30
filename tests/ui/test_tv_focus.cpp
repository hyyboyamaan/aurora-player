#include "aurora/domain/playback/TvFocusModel.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::playback;

TEST_CASE("Slice 117: TvLayoutProfile overscan margins and D-pad focus navigation",
          "[ui][tv_focus]") {
    // 1080p & 4K overscan-safe margins (5%).
    const auto m1080 = TvLayoutProfile::overscanSafeMargins(1920, 1080);
    REQUIRE(m1080.horizontalPx == 96);
    REQUIRE(m1080.verticalPx == 54);

    const auto m4k = TvLayoutProfile::overscanSafeMargins(3840, 2160);
    REQUIRE(m4k.horizontalPx == 192);
    REQUIRE(m4k.verticalPx == 108);

    const auto tvProf = TvLayoutProfile::create(false, true, 1920);
    REQUIRE(tvProf.largeScreenMode);
    REQUIRE(tvProf.focusRingWidthPx == 3);

    // D-pad grid traversal + focus memory + no focus traps.
    TvFocusNavigator nav;
    nav.registerScreen("library", 6, 3);
    nav.registerScreen("player", 3, 3);

    nav.enterScreen("library");
    REQUIRE(nav.focusedIndex() == 0);
    REQUIRE(nav.moveFocus(DpadDirection::Right));
    REQUIRE(nav.focusedIndex() == 1);
    REQUIRE(nav.moveFocus(DpadDirection::Down));
    REQUIRE(nav.focusedIndex() == 4);

    // Switch to player and back -> focus index 4 remembered on library.
    nav.enterScreen("player");
    REQUIRE(nav.focusedIndex() == 0);
    // Left at column 0 signals back-rail transition (never traps focus).
    REQUIRE(nav.moveFocus(DpadDirection::Left));
    REQUIRE(nav.backRailRequested());

    nav.enterScreen("library");
    REQUIRE(nav.focusedIndex() == 4);
}
