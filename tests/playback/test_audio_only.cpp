#include "aurora/app/playback/AudioOnlyController.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::app::playback;

} // namespace

TEST_CASE("Slice 175: Audio-only mode disables video decode and preserves position",
          "[audio_only]") {
    AudioOnlyController ctrl;

    // Video file starts with rendering active
    ctrl.onMediaLoaded(false);
    REQUIRE_FALSE(ctrl.state().audioOnly);
    REQUIRE(ctrl.state().renderSurfaceActive);
    REQUIRE(ctrl.state().mpvVidProperty == "auto");

    // Toggle audio-only at 30s
    ctrl.setUserAudioOnly(true, 30'000);
    REQUIRE(ctrl.state().audioOnly);
    REQUIRE_FALSE(ctrl.state().renderSurfaceActive);
    REQUIRE(ctrl.state().mpvVidProperty == "no");
    ctrl.recordFrameDrawn();
    REQUIRE(ctrl.state().framesDrawnWhileAudioOnly == 0);

    // Exit audio-only restores video at 30s
    ctrl.setUserAudioOnly(false, 30'000);
    REQUIRE_FALSE(ctrl.state().audioOnly);
    REQUIRE(ctrl.state().renderSurfaceActive);
    REQUIRE(ctrl.state().mpvVidProperty == "auto");
    REQUIRE(ctrl.state().preservedPositionMs == 30'000);

    // Android background lifecycle switches to audio-only and restores on foreground
    ctrl.onBackgroundChanged(true, true, 45'000);
    REQUIRE(ctrl.state().audioOnly);
    REQUIRE(ctrl.state().mpvVidProperty == "no");
    ctrl.onBackgroundChanged(false, true, 45'000);
    REQUIRE_FALSE(ctrl.state().audioOnly);
    REQUIRE(ctrl.state().mpvVidProperty == "auto");
}
