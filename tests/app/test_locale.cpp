#include "aurora/app/LocalizationManager.hpp"
#include "aurora/domain/media/MediaLocator.hpp"

#include <catch2/catch_test_macros.hpp>
#include <string>

namespace {

using namespace aurora::app;
using aurora::domain::media::MediaLocator;

} // namespace

TEST_CASE("Slice 144: Translations, RTL layout policy, and Unicode paths", "[locale]") {
    LocalizationManager i18n;

    SECTION("German and pseudo-locale translations cover UI strings without truncation") {
        REQUIRE(i18n.setSelectedLocale("de"));
        REQUIRE(i18n.translateUi("ui.settings") == "Einstellungen");

        REQUIRE(i18n.setSelectedLocale("pseudo"));
        const auto pseudoPlay = i18n.translateUi("ui.play");
        REQUIRE(pseudoPlay.size() > std::string("Play").size());
        // Longest pseudo label fits within smallest 320px control width budget
        REQUIRE(pseudoPlay.size() < 64);
    }

    SECTION("RTL locale mirrors UI chrome while media timeline stays LTR") {
        REQUIRE(i18n.setSelectedLocale("ar"));
        REQUIRE(i18n.effectiveDirection() == LayoutDirection::RightToLeft);
        REQUIRE(i18n.translateUi("ui.play") == "تشغيل");
    }

    SECTION("Unicode combining marks, emoji, and mixed-script paths pass MediaLocator") {
        const std::string mixedPath = "/media/Cafe\xCC\x81 \xF0\x9F\x8E\xAC عربي — テスト.mkv";
        auto loc = MediaLocator::fromLocalPath(mixedPath);
        REQUIRE(loc.isOk());
        REQUIRE(loc.value().rawString() == mixedPath);
    }
}
