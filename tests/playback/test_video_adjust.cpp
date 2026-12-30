#include "aurora/domain/playback/VideoAdjustModel.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::playback;

TEST_CASE("Slice 100: VideoAdjustModel enforces capability matrix, bounds, and resets",
          "[playback][video_adjust]") {
    VideoAdjustModel model;
    VideoAdjustCapabilities caps;
    caps.brightness = true;
    caps.contrast = true;
    caps.saturation = false;
    caps.hue = false;
    caps.gamma = true;
    model.setCapabilities(caps);

    REQUIRE(caps.anySupported());
    REQUIRE(model.setControl(VideoAdjustControl::Brightness, 250));
    REQUIRE(model.values().brightness == 100);
    REQUIRE_FALSE(model.setControl(VideoAdjustControl::Saturation, 30));
    REQUIRE(model.values().saturation == 0);
    REQUIRE(model.setControl(VideoAdjustControl::Gamma, -150));
    REQUIRE(model.values().gamma == -100);

    model.resetControl(VideoAdjustControl::Brightness);
    REQUIRE(model.values().brightness == 0);
    REQUIRE(model.values().gamma == -100);

    model.resetAll();
    REQUIRE(model.values() == VideoAdjustValues{});
    REQUIRE(VideoAdjustModel::mpvPropertyName(VideoAdjustControl::Hue) == "hue");
    REQUIRE_FALSE(VideoAdjustModel::explanationNote().empty());
}
