#include "aurora/domain/playback/AudioOutputConfig.hpp"

#include <catch2/catch_test_macros.hpp>

namespace {

using namespace aurora::domain::playback;

} // namespace

TEST_CASE("Slice 165: Audio downmix, passthrough conflicts, and PCM fallback", "[audio_output]") {
    AudioOutputConfig cfg;
    REQUIRE_FALSE(cfg.passthroughEnabled);
    REQUIRE(toMpvAudioChannels(TargetChannelLayout::Stereo) == "stereo");

    cfg.layout = TargetChannelLayout::Stereo;
    cfg.normalizeDownmix = true;
    REQUIRE(validateAudioOutputConfig(cfg).isOk());

    AudioOutputConfig badCfg = cfg;
    badCfg.passthroughFormats = {"unknown_codec"};
    REQUIRE(validateAudioOutputConfig(badCfg).isErr());

    // Passthrough conflict table notices
    cfg.passthroughEnabled = true;
    cfg.passthroughFormats = {"ac3", "dts"};
    REQUIRE(toMpvAudioSpdif(cfg.passthroughFormats) == "ac3,dts");
    const auto notices = evaluatePassthroughConflicts(cfg, true, true, 125, 1.5);
    REQUIRE(notices.size() == 5);

    // Fault-injection fallback when device refuses passthrough
    const auto fallback = attemptPassthroughWithFallback(cfg, false);
    REQUIRE_FALSE(fallback.activePassthrough);
    REQUIRE(fallback.fellBackToPcm);
    REQUIRE(fallback.notice.find("PCM") != std::string::npos);

    const auto okPassthrough = attemptPassthroughWithFallback(cfg, true);
    REQUIRE(okPassthrough.activePassthrough);
    REQUIRE_FALSE(okPassthrough.fellBackToPcm);
}
