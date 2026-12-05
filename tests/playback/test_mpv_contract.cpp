#include "aurora/playback/mpv/MpvEngine.hpp"
#include "contract/EngineContractTests.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <memory>

using namespace aurora::domain::media;
using namespace aurora::playback;
using namespace aurora::playback::mpv;
using namespace aurora::tests::playback;

TEST_CASE("EngineContractTests pass for MpvEngine with synthetic fixture", "[playback][engine_contract][mpv]") {
    const std::filesystem::path fixturePath =
        std::filesystem::path(AURORA_FIXTURES_DIR) / "h264_aac.mp4";
    if (!std::filesystem::exists(fixturePath)) {
        SKIP("h264_aac.mp4 fixture not present (ffmpeg unavailable)");
    }

    EngineContractConfig cfg{
        .createEngine = []() {
            return std::make_unique<MpvEngine>(
                MpvEngineConfig{.vo = "null", .ao = "null", .allowNetwork = false}
            );
        },
        .validLocator = MediaLocator::fromLocalPath(fixturePath.string()).value(),
        .driveLoadToReady = {},
    };
    runEngineContractSuite(cfg);
}
