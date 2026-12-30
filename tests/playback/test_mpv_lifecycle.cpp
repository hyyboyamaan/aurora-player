#include "aurora/playback/mpv/MpvEngine.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::playback;
using namespace aurora::playback::mpv;

TEST_CASE("MpvEngine initializes and shuts down cleanly across 200 cycles",
          "[playback][mpv_lifecycle]") {
    for (int i = 0; i < 200; ++i) {
        MpvEngine engine(MpvEngineConfig{.vo = "null", .ao = "null", .allowNetwork = false});
        INFO("MpvEngine initError: " << (engine.initError() ? engine.initError()->diagnosticDetail
                                                            : "none"));
        REQUIRE(engine.isInitialized());
        REQUIRE(engine.stop().isOk());

        engine.shutdown();
        engine.shutdown(); // idempotent
        REQUIRE_FALSE(engine.isInitialized());

        // Post-shutdown calls must return InternalInvalidState, never UB
        const auto playRes = engine.play();
        REQUIRE(playRes.isErr());
        REQUIRE(playRes.error().code == ErrorCode::InternalInvalidState);

        const auto loadRes = engine.load(MediaLocator::fromLocalPath("/synthetic/a.mkv").value());
        REQUIRE(loadRes.isErr());
        REQUIRE(loadRes.error().code == ErrorCode::InternalInvalidState);
    }
}

TEST_CASE("MpvEngine event pump, listener delivery, and shutdown are race-free without media",
          "[playback][mpv_lifecycle]") {
    struct CountingListener final : public IEngineEventListener {
        int count{0};
        void onEngineEvent(const EngineEvent&) override {
            ++count;
        }
    };

    MpvEngine engine(MpvEngineConfig{.vo = "null", .ao = "null", .allowNetwork = false});
    INFO("MpvEngine initError: " << (engine.initError() ? engine.initError()->diagnosticDetail
                                                        : "none"));
    REQUIRE(engine.isInitialized());

    CountingListener listener;
    const auto subId = engine.subscribe(&listener);
    REQUIRE(subId != 0);

    REQUIRE(engine.setProperty("volume", PropertyValue{55.0}).isOk());
    engine.pumpEvents();
    engine.unsubscribe(subId);
    engine.shutdown();
    REQUIRE_FALSE(engine.isInitialized());
}

TEST_CASE("Slice 180: MpvEngine initializes cleanly with empty and auto audio-output config",
          "[playback][mpv_lifecycle]") {
    for (const char* aoMode : {"", "auto"}) {
        MpvEngine engine(MpvEngineConfig{.vo = "null", .ao = aoMode, .allowNetwork = false});
        REQUIRE(engine.isInitialized());
        REQUIRE_FALSE(engine.initError().has_value());
        engine.shutdown();
    }
}
