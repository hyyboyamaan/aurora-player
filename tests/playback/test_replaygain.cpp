#include "aurora/domain/playback/ReplayGainModel.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::playback;

TEST_CASE("Slice 105: ReplayGainModel gain math, clipping prevention, and missing-tag fallback",
          "[playback][replaygain]") {
    ReplayGainConfig cfg;
    REQUIRE(cfg.mode == ReplayGainMode::Off);
    REQUIRE(ReplayGainModel::mpvReplayGainOption(ReplayGainMode::Track) == "track");
    REQUIRE(ReplayGainModel::mpvReplayGainOption(ReplayGainMode::Album) == "album");

    ReplayGainTags tags;
    tags.trackGainDb = -3.0;
    tags.trackPeak = 0.8; // max safe gain = 20*log10(1/0.8) ~= +1.938 dB
    tags.albumGainDb = -5.5;
    tags.albumPeak = 0.9;

    // Track mode + high preamp triggers clip prevention.
    cfg.mode = ReplayGainMode::Track;
    cfg.preampDb = 8.0; // -3 + 8 = +5 dB > +1.938 dB
    cfg.clipPrevention = true;
    const auto evalClip = ReplayGainModel::evaluate(tags, cfg);
    REQUIRE(evalClip.clipGuarded);
    REQUIRE(evalClip.appliedGainDb == Catch::Approx(1.9382).margin(0.01));

    // Missing tags fall back to fallbackGainDb.
    cfg.preampDb = 0.0;
    cfg.fallbackGainDb = -2.0;
    const auto evalMissing = ReplayGainModel::evaluate(ReplayGainTags{}, cfg);
    REQUIRE(evalMissing.usedFallback);
    REQUIRE(evalMissing.appliedGainDb == Catch::Approx(-2.0));

    // Loudnorm filter.
    REQUIRE(ReplayGainModel::buildLoudnormFilter(false).empty());
    REQUIRE(ReplayGainModel::buildLoudnormFilter(true).find("dynaudnorm") != std::string::npos);
}
