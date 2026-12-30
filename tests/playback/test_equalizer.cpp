#include "aurora/domain/playback/EqualizerModel.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <limits>

using namespace aurora::domain::playback;

TEST_CASE("Slice 099: EqualizerModel bounds, presets, clipping safeguard, and filter generation",
          "[playback][equalizer]") {
    auto bass = EqualizerModel::fromPreset(EqualizerPreset::BassBoost);
    REQUIRE(bass.enabled);
    REQUIRE(bass.bandsDb[0] == Catch::Approx(6.0));
    REQUIRE(EqualizerModel::isClippingRisk(bass, 1.0));

    // Soft-boost > 100% requires limiterEnabled.
    EqualizerState noLimiter = bass;
    noLimiter.limiterEnabled = false;
    REQUIRE_FALSE(EqualizerModel::isSoftBoostAllowed(noLimiter, 1.25));
    REQUIRE(EqualizerModel::isSoftBoostAllowed(bass, 1.25));

    // Sanitize clamps out-of-range & NaN values safely.
    EqualizerState dirty;
    dirty.enabled = true;
    dirty.bandsDb[0] = 999.0;
    dirty.bandsDb[1] = std::numeric_limits<double>::quiet_NaN();
    dirty.balance = -5.0;
    const auto clean = EqualizerModel::sanitize(dirty);
    REQUIRE(clean.bandsDb[0] == Catch::Approx(12.0));
    REQUIRE(clean.bandsDb[1] == Catch::Approx(0.0));
    REQUIRE(clean.balance == Catch::Approx(-1.0));

    // Typed filter chain includes equalizer + alimiter when enabled.
    const auto af = EqualizerModel::buildMpvAfFilterChain(bass);
    REQUIRE(af.find("equalizer=f=31:t=q:w=1.41:g=6.00") != std::string::npos);
    REQUIRE(af.find("alimiter=limit=0.98") != std::string::npos);

    // Night mode adds DRC.
    const auto night = EqualizerModel::fromPreset(EqualizerPreset::Night);
    REQUIRE(EqualizerModel::buildMpvAfFilterChain(night).find("acompressor=") != std::string::npos);

    // Flat & disabled produces empty chain.
    REQUIRE(EqualizerModel::buildMpvAfFilterChain(EqualizerModel::fromPreset(EqualizerPreset::Flat))
                .empty());

    // JSON persistence roundtrip.
    const auto json = EqualizerModel::serializeJson(bass);
    const auto restored = EqualizerModel::deserializeJson(json);
    REQUIRE(restored.enabled == bass.enabled);
    REQUIRE(restored.bandsDb[0] == Catch::Approx(bass.bandsDb[0]));
}
