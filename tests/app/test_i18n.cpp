#include "aurora/app/LocalizationManager.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::app;

} // namespace

TEST_CASE("Slice 143: Localization infrastructure, error routing, and 3-locale formatting",
          "[i18n]") {
    LocalizationManager i18n;

    REQUIRE(i18n.selectedLocale() == "system");
    REQUIRE(i18n.effectiveLocale() == "en");
    REQUIRE(i18n.translateErrorKey("error.playback.open_failed") == "Unable to open media file.");
    REQUIRE(i18n.formatNumber(1234567) == "1,234,567");
    REQUIRE(i18n.formatDate(2026, 12, 30) == "2026-12-30");
    REQUIRE(i18n.formatFileSize(1572864) == "1.5 MiB");
    REQUIRE(i18n.translateUi("ui.items", 1) == "1 item");
    REQUIRE(i18n.translateUi("ui.items", 3) == "3 items");

    // German locale
    REQUIRE(i18n.setSelectedLocale("de"));
    REQUIRE(i18n.effectiveDirection() == LayoutDirection::LeftToRight);
    REQUIRE(i18n.translateErrorKey("error.playback.open_failed") ==
            "Mediendatei konnte nicht geoeffnet werden.");
    REQUIRE(i18n.formatNumber(1234567) == "1.234.567");
    REQUIRE(i18n.formatDate(2026, 12, 30) == "30.12.2026");
    REQUIRE(i18n.formatFileSize(1572864) == "1,5 MiB");

    // Arabic RTL locale
    REQUIRE(i18n.setSelectedLocale("ar"));
    REQUIRE(i18n.effectiveDirection() == LayoutDirection::RightToLeft);
    REQUIRE(i18n.formatDuration(3661000) == "1:01:01");

    // Unknown locale rejected safely
    REQUIRE_FALSE(i18n.setSelectedLocale("xx_INVALID"));
}
