#include <algorithm>
#include <aurora/domain/playback/RenderQualityProfile.hpp>
#include <catch2/catch_test_macros.hpp>

using aurora::domain::playback::mapRenderProfileOptions;
using aurora::domain::playback::RenderCapabilities;
using aurora::domain::playback::RenderOptionEntry;
using aurora::domain::playback::RenderProfileId;
using aurora::domain::playback::specForProfile;
using aurora::domain::playback::toString;

namespace {

bool containsKey(const std::vector<RenderOptionEntry>& entries, const std::string& key) {
    return std::any_of(entries.begin(), entries.end(),
                       [&](const RenderOptionEntry& e) { return e.key == key; });
}

} // namespace

TEST_CASE("Slice 177: Render quality profiles map verified mpv options", "[render_profiles]") {
    REQUIRE(toString(RenderProfileId::Fast) == "fast");
    REQUIRE(toString(RenderProfileId::Balanced) == "balanced");
    REQUIRE(toString(RenderProfileId::Quality) == "quality");

    const auto fastSpec = specForProfile(RenderProfileId::Fast);
    REQUIRE(fastSpec.scale == "bilinear");
    REQUIRE_FALSE(fastSpec.deband);
    REQUIRE_FALSE(fastSpec.interpolation);

    const auto balancedSpec = specForProfile(RenderProfileId::Balanced);
    REQUIRE(balancedSpec.scale == "spline36");
    REQUIRE(balancedSpec.dscale == "hermite");

    const auto qualitySpec = specForProfile(RenderProfileId::Quality);
    REQUIRE(qualitySpec.scale == "ewa_lanczossharp");
    REQUIRE(qualitySpec.deband);
    REQUIRE(qualitySpec.interpolation);
}

TEST_CASE("Slice 177: Capability gating omits unsupported render options", "[render_profiles]") {
    RenderCapabilities full{};
    const auto qualityAll = mapRenderProfileOptions(RenderProfileId::Quality, full);
    REQUIRE(containsKey(qualityAll, "scale"));
    REQUIRE(containsKey(qualityAll, "deband"));
    REQUIRE(containsKey(qualityAll, "interpolation"));
    REQUIRE(containsKey(qualityAll, "tscale"));

    RenderCapabilities minimal{};
    minimal.customScalers = false;
    minimal.deband = false;
    minimal.interpolation = false;
    const auto qualityNone = mapRenderProfileOptions(RenderProfileId::Quality, minimal);
    REQUIRE(qualityNone.empty());
}
