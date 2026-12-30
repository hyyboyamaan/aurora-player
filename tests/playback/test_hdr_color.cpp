#include "aurora/domain/playback/ColorPipeline.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::playback;

TEST_CASE("Slice 102: ColorPipeline HDR detection, SDR tone-mapping, and color range",
          "[playback][hdr_color]") {
    SourceColorInfo hdr10{"bt.2020", "pq", ColorPipeline::parseColorRange("limited")};
    REQUIRE(hdr10.isHdr());
    REQUIRE(hdr10.range == ColorRange::Limited);

    // SDR display tone-maps HDR -> SDR.
    auto sdrOpts = ColorPipeline::mpvColorOptions(hdr10, HdrToneMapMode::Auto, false);
    REQUIRE(sdrOpts[0].first == "tone-mapping");
    REQUIRE(sdrOpts[0].second == "bt.2446a");
    REQUIRE(sdrOpts[1].first == "target-colorspace-hint");
    REQUIRE(sdrOpts[1].second == "no");
    REQUIRE(sdrOpts[2].first == "video-output-levels");
    REQUIRE(sdrOpts[2].second == "limited");

    // Force SDR tone-map overrides even on HDR-capable display.
    auto forcedOpts = ColorPipeline::mpvColorOptions(hdr10, HdrToneMapMode::ForceSdrToneMap, true);
    REQUIRE(forcedOpts[0].first == "tone-mapping");
    REQUIRE(forcedOpts[1].second == "no");

    // SDR source is not treated as HDR.
    SourceColorInfo sdr{"bt.709", "bt.1886", ColorPipeline::parseColorRange("full")};
    REQUIRE_FALSE(sdr.isHdr());
    auto sdrOut = ColorPipeline::mpvColorOptions(sdr, HdrToneMapMode::Auto, false);
    REQUIRE(sdrOut[0].first == "target-colorspace-hint");
    REQUIRE(sdrOut[1].second == "full");
}
