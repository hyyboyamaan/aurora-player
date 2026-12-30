#include <aurora/app/playback/StreamQualitySelector.hpp>
#include <catch2/catch_test_macros.hpp>

using aurora::app::playback::StreamQualityPolicy;
using aurora::app::playback::StreamQualitySelector;
using aurora::app::playback::StreamSelectionMode;
using aurora::app::playback::StreamVariant;

TEST_CASE("Slice 178: StreamQualitySelector handles local hiding, caps, fixed, and rate limit",
          "[stream_quality]") {
    StreamQualitySelector selector;

    selector.setSourceContext(false, true);
    REQUIRE_FALSE(selector.isQualityMenuVisible());
    const auto localAttempt = selector.applyPolicy(StreamQualityPolicy{}, 1000);
    REQUIRE_FALSE(localAttempt.applied);
    REQUIRE(localAttempt.error.has_value());

    selector.setSourceContext(true, true);
    selector.setVariants({
        StreamVariant{"360p", 800'000, 640, 360, "h264"},
        StreamVariant{"720p", 2'500'000, 1280, 720, "h264"},
        StreamVariant{"1080p", 5'000'000, 1920, 1080, "h264"},
    });
    REQUIRE(selector.isQualityMenuVisible());

    const auto autoRes = selector.applyPolicy(
        StreamQualityPolicy{StreamSelectionMode::Auto, "", 0, 0, 2000}, 10'000);
    REQUIRE(autoRes.applied);
    REQUIRE(autoRes.selectedVariant.has_value());
    REQUIRE(autoRes.selectedVariant->id == "1080p");

    // Rate limited within 2000ms
    const auto limitedRes = selector.applyPolicy(
        StreamQualityPolicy{StreamSelectionMode::Fixed, "360p", 0, 0, 2000}, 10'500);
    REQUIRE_FALSE(limitedRes.applied);
    REQUIRE(limitedRes.rateLimited);

    // Allowed after cooldown
    const auto capRes = selector.applyPolicy(
        StreamQualityPolicy{StreamSelectionMode::MaxResolution, "", 720, 0, 2000}, 13'000);
    REQUIRE(capRes.applied);
    REQUIRE(capRes.selectedVariant->id == "720p");

    const auto bitrateRes = selector.applyPolicy(
        StreamQualityPolicy{StreamSelectionMode::MaxBitrate, "", 0, 1'000'000, 2000}, 16'000);
    REQUIRE(bitrateRes.applied);
    REQUIRE(bitrateRes.selectedVariant->id == "360p");
}
