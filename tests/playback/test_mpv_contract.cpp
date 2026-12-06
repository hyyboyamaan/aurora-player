#include "aurora/playback/mpv/MpvEngine.hpp"
#include "contract/EngineContractTests.hpp"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <memory>

using namespace aurora::domain::media;
using namespace aurora::playback;
using namespace aurora::playback::mpv;
using namespace aurora::tests::playback;

TEST_CASE("EngineContractTests pass for MpvEngine with synthetic fixture",
          "[playback][engine_contract][mpv]") {
    const std::filesystem::path fixturePath =
        std::filesystem::path(AURORA_FIXTURES_DIR) / "h264_aac.mp4";
    if (!std::filesystem::exists(fixturePath)) {
        SKIP("h264_aac.mp4 fixture not present (ffmpeg unavailable)");
    }

    EngineContractConfig cfg{
        .createEngine =
            []() {
                return std::make_unique<MpvEngine>(
                    MpvEngineConfig{.vo = "null", .ao = "null", .allowNetwork = false});
            },
        .validLocator = MediaLocator::fromLocalPath(fixturePath.string()).value(),
        .driveLoadToReady =
            [](IPlaybackEngine& engine) {
                auto& mpv = static_cast<MpvEngine&>(engine);
                REQUIRE(mpv.waitForState(aurora::domain::playback::PlaybackState::Playing));
            },
        .driveToEnded =
            [](IPlaybackEngine& engine) {
                auto& mpv = static_cast<MpvEngine&>(engine);
                REQUIRE(mpv.waitForState(aurora::domain::playback::PlaybackState::Ended,
                                         std::chrono::seconds(6)));
            },
        .drainEvents =
            [](IPlaybackEngine& engine) { static_cast<MpvEngine&>(engine).pumpEvents(); },
        .propertyProbes =
            {
                PropertyProbe{"mute", PropertyValue{true}},
                PropertyProbe{"volume", PropertyValue{75.0}},
            },
    };
    runEngineContractSuite(cfg);
}

TEST_CASE("MpvEngine getProperty returns typed bool, int64, double, and string values",
          "[playback][engine_contract][mpv]") {
    MpvEngine engine(MpvEngineConfig{.vo = "null", .ao = "null", .allowNetwork = false});
    INFO("MpvEngine initError: " << (engine.initError() ? engine.initError()->diagnosticDetail
                                                        : "none"));
    REQUIRE(engine.isInitialized());

    REQUIRE(engine.setProperty("mute", PropertyValue{true}).isOk());
    const auto muteProp = engine.getProperty("mute");
    REQUIRE(muteProp.isOk());
    REQUIRE(std::holds_alternative<bool>(muteProp.value()));
    REQUIRE(std::get<bool>(muteProp.value()) == true);

    REQUIRE(engine.setProperty("volume", PropertyValue{65.0}).isOk());
    const auto volProp = engine.getProperty("volume");
    REQUIRE(volProp.isOk());
    REQUIRE(std::holds_alternative<double>(volProp.value()));
    REQUIRE(std::get<double>(volProp.value()) == 65.0);

    const auto countProp = engine.getProperty("track-list/count");
    REQUIRE(countProp.isOk());
    REQUIRE(std::holds_alternative<std::int64_t>(countProp.value()));
    REQUIRE(std::get<std::int64_t>(countProp.value()) == 0);

    const auto voProp = engine.getProperty("vo");
    REQUIRE(voProp.isOk());
    REQUIRE(std::holds_alternative<std::string>(voProp.value()));
    REQUIRE(std::get<std::string>(voProp.value()) == "null");

    REQUIRE(engine.getProperty("nonexistent.property.key").isErr());
    engine.shutdown();
}

TEST_CASE("MpvEngine emits live TracksChanged from multi_track.mkv",
          "[playback][engine_contract][mpv]") {
    const std::filesystem::path fixturePath =
        std::filesystem::path(AURORA_FIXTURES_DIR) / "multi_track.mkv";
    if (!std::filesystem::exists(fixturePath)) {
        SKIP("multi_track.mkv fixture not present");
    }

    MpvEngine engine(MpvEngineConfig{.vo = "null", .ao = "null", .allowNetwork = false});
    INFO("MpvEngine initError: " << (engine.initError() ? engine.initError()->diagnosticDetail
                                                        : "none"));
    REQUIRE(engine.isInitialized());
    RecordingEventListener listener;
    const auto subId = engine.subscribe(&listener);

    REQUIRE(engine.load(MediaLocator::fromLocalPath(fixturePath.string()).value()).isOk());
    REQUIRE(engine.waitForState(aurora::domain::playback::PlaybackState::Playing));

    std::vector<aurora::domain::playback::TrackInfo> observedTracks;
    for (const auto& ev : listener.events) {
        if (const auto* tc = std::get_if<events::TracksChanged>(&ev)) {
            observedTracks = tc->tracks;
        }
    }
    REQUIRE(observedTracks.size() >= 2);

    engine.unsubscribe(subId);
    engine.shutdown();
}

TEST_CASE("MpvEngine delivers events outside mutex without deadlocking on re-entrant engine calls",
          "[playback][engine_contract][mpv]") {
    MpvEngine engine(MpvEngineConfig{.vo = "null", .ao = "null", .allowNetwork = false});
    INFO("MpvEngine initError: " << (engine.initError() ? engine.initError()->diagnosticDetail
                                                        : "none"));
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
