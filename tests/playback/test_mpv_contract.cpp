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
        .driveLoadToReady = [](IPlaybackEngine& engine) {
            auto& mpv = static_cast<MpvEngine&>(engine);
            REQUIRE(mpv.waitForState(aurora::domain::playback::PlaybackState::Playing));
        },
        .drainEvents = [](IPlaybackEngine& engine) {
            static_cast<MpvEngine&>(engine).pumpEvents();
        },
    };
    runEngineContractSuite(cfg);
}

TEST_CASE("MpvEngine delivers events outside mutex without deadlocking on re-entrant engine calls", "[playback][engine_contract][mpv]") {
    MpvEngine engine(MpvEngineConfig{.vo = "null", .ao = "null", .allowNetwork = false});
    REQUIRE(engine.isInitialized());

    struct ReentrantProbeListener final : public IEngineEventListener {
        MpvEngine& eng;
        SubscriptionId id{0};
        int calls{0};
        explicit ReentrantProbeListener(MpvEngine& e) : eng(e) {}
        void onEngineEvent(const EngineEvent&) override {
            ++calls;
            (void)eng.capabilities();
            (void)eng.state();
            if (id != 0) {
                eng.unsubscribe(id);
                id = 0;
            }
        }
    } listener(engine);

    listener.id = engine.subscribe(&listener);
    const std::filesystem::path fixturePath =
        std::filesystem::path(AURORA_FIXTURES_DIR) / "h264_aac.mp4";
    if (!std::filesystem::exists(fixturePath)) {
        SKIP("h264_aac.mp4 fixture not present");
    }

    REQUIRE(engine.load(MediaLocator::fromLocalPath(fixturePath.string()).value()).isOk());
    engine.pumpEvents();
    REQUIRE(listener.calls == 1);
    engine.shutdown();
}
