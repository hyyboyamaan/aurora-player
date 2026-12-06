#include "contract/EngineContractTests.hpp"
#include "support/MockEngine.hpp"
#include "support/TestClock.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <memory>

using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::playback;
using namespace aurora::tests::playback;
using namespace std::chrono_literals;

TEST_CASE("EngineContractTests pass for MockEngine", "[playback][engine_contract]") {
    FakeClock clock;
    EngineContractConfig cfg{
        .createEngine = [&clock]() { return std::make_unique<MockEngine>(&clock); },
        .validLocator = MediaLocator::fromLocalPath("/synthetic/sample.mkv").value(),
        .driveLoadToReady =
            [](IPlaybackEngine& engine) { static_cast<MockEngine&>(engine).completeLoad(); },
        .driveToEnded =
            [](IPlaybackEngine& engine) { static_cast<MockEngine&>(engine).emitEndOfFile(); },
        .drainEvents =
            [](IPlaybackEngine& engine) { static_cast<MockEngine&>(engine).pumpEvents(); },
    };
    runEngineContractSuite(cfg);
}

TEST_CASE("MockEngine deterministic timeline uses FakeClock without sleeps",
          "[playback][engine_contract]") {
    FakeClock clock(1000ms);
    MockEngine engine(&clock);
    engine.setScriptedDuration(10000ms);

    RecordingEventListener listener;
    engine.subscribe(&listener);

    REQUIRE(engine.load(MediaLocator::fromLocalPath("/synthetic/a.mkv").value()).isOk());
    engine.completeLoad();
    REQUIRE(engine.state() == PlaybackState::Playing);

    engine.advancePlayback(4000ms);
    REQUIRE(clock.nowMs() == 5000ms);
    REQUIRE(engine.state() == PlaybackState::Playing);

    engine.advancePlayback(7000ms);
    engine.pumpEvents();
    REQUIRE(clock.nowMs() == 12000ms);
    REQUIRE(engine.state() == PlaybackState::Ended);

    const bool sawEof =
        std::any_of(listener.events.begin(), listener.events.end(), [](const EngineEvent& ev) {
            return std::holds_alternative<events::EndOfFile>(ev);
        });
    REQUIRE(sawEof);
    engine.shutdown();
}

TEST_CASE("MockEngine fault-injection hooks behave deterministically",
          "[playback][engine_contract]") {
    FakeClock clock;
    MockEngine engine(&clock);
    RecordingEventListener listener;
    engine.subscribe(&listener);

    // 1. Load failure injection
    engine.injectLoadFailure(makeError(ErrorCode::FileNotFound, "error.file.not_found", "missing"));
    const auto failRes = engine.load(MediaLocator::fromLocalPath("/missing.mkv").value());
    REQUIRE(failRes.isErr());
    REQUIRE(engine.state() == PlaybackState::Error);

    // 2. Recover via new load -> mid-play error injection
    REQUIRE(engine.load(MediaLocator::fromLocalPath("/ok.mkv").value()).isOk());
    engine.completeLoad();
    engine.injectMidPlayError(makeError(ErrorCode::PlaybackDecoderError, "error.playback.decode"));
    REQUIRE(engine.state() == PlaybackState::Error);

    // 3. Event flood & out-of-order position event
    engine.pumpEvents();
    const std::size_t beforeCount = listener.events.size();
    engine.injectEventFlood(50);
    engine.injectOutOfOrderPositionEvent(10ms);
    engine.pumpEvents();
    REQUIRE(listener.events.size() == beforeCount + 51);

    // 4. Slow shutdown tracked via FakeClock (zero real sleep)
    engine.setSimulatedShutdownDuration(250ms);
    const auto beforeShutdown = clock.nowMs();
    engine.shutdown();
    REQUIRE(clock.nowMs() == beforeShutdown + 250ms);
    REQUIRE(engine.isShutDown());
}
