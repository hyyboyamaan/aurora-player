// Header-leak test: this translation unit includes ONLY the public playback
// interface and must compile without any libmpv headers on the include path.
#include "aurora/playback/EngineEvents.hpp"
#include "aurora/playback/EngineTypes.hpp"
#include "aurora/playback/IPlaybackEngine.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("Public playback interface compiles without libmpv headers", "[playback][mpv_mapper]") {
    aurora::playback::LoadOptions opts{};
    REQUIRE(opts.hardwareDecode);
}
