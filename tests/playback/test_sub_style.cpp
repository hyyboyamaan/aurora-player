#include "aurora/domain/playback/SubtitleStyle.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::playback;

TEST_CASE("Slice 106: SubtitleStyleModel presets, sanitization, dynamic margin, and ASS override",
          "[playback][sub_style]") {
    const auto def = SubtitleStyleModel::fromPreset(SubtitleStylePreset::Default);
    REQUIRE(def.fontSizePx == 44);
    REQUIRE_FALSE(def.overrideAssStyles);

    const auto hc = SubtitleStyleModel::fromPreset(SubtitleStylePreset::HighContrast);
    REQUIRE(hc.textColor == "#FFFF00");
    REQUIRE(hc.backgroundOpacity == 0.80);

    // Malformed values sanitized safely.
    SubtitleStyle dirty;
    dirty.fontSizePx = 999;
    dirty.textColor = "not-a-color";
    dirty.fontFamily = "Arial;\nInjected";
    dirty.bottomMarginPx = 20;
    dirty.overrideAssStyles = true;

    const auto props = SubtitleStyleModel::toMpvProperties(dirty, 80);
    auto findProp = [&](std::string_view key) -> std::string {
        for (const auto& [k, v] : props) {
            if (k == key) {
                return v;
            }
        }
        return {};
    };
    REQUIRE(findProp("sub-font-size") == "96");
    REQUIRE(findProp("sub-color") == "#FFFFFF");
    REQUIRE(findProp("sub-font") == "ArialInjected");
    REQUIRE(findProp("sub-margin-y") == "80");
    REQUIRE(findProp("sub-ass-override") == "force");
}
