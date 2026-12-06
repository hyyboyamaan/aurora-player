#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/app/playback/SeekBarModel.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "fakes/InMemoryAppFakes.hpp"
#include "support/MockEngine.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cmath>
#include <limits>
#include <string>

using namespace aurora::app;
using namespace aurora::app::concurrency;
using namespace aurora::app::playback;
using namespace aurora::app::storage;
using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::tests::app;
using namespace aurora::tests::playback;
using namespace std::chrono_literals;

namespace {

class AlwaysExistsFs final : public IFileSystem {
  public:
    bool exists(std::string_view) const noexcept override {
        return true;
    }
    Result<void> ensureDirectory(std::string_view) override {
        return Result<void>::ok();
    }
    Result<std::string> readFile(std::string_view) const override {
        return Result<std::string>::ok({});
    }
    Result<void> writeTempAndSync(std::string_view, std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> renameFile(std::string_view, std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> copyFile(std::string_view, std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> removeFile(std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> removeDirectoryRecursive(std::string_view) override {
        return Result<void>::ok();
    }
};

} // namespace

TEST_CASE("formatMediaTime handles hours rollover, negative values, and NaN/Inf safely",
          "[app][seek]") {
    REQUIRE(formatMediaTime(0ms) == "00:00");
    REQUIRE(formatMediaTime(59000ms) == "00:59");
    REQUIRE(formatMediaTime(60000ms) == "01:00");
    REQUIRE(formatMediaTime(3600000ms) == "1:00:00");
    REQUIRE(formatMediaTime(3661000ms) == "1:01:01");
    REQUIRE(formatMediaTime(360000000ms) == "100:00:00");
    REQUIRE(formatMediaTime(-5000ms) == "00:00");

    REQUIRE(formatMediaTimeSeconds(std::numeric_limits<double>::quiet_NaN()) == "00:00");
    REQUIRE(formatMediaTimeSeconds(std::numeric_limits<double>::infinity()) == "00:00");
    REQUIRE(formatMediaTimeSeconds(-12.5) == "00:00");
    REQUIRE(formatMediaTimeSeconds(65.0) == "01:05");
}

TEST_CASE("SeekBarModel suppresses engine updates while scrubbing and throttles seeks",
          "[app][seek]") {
    FakeAppClock clock;
    SeekBarModel bar(&clock, 100);
    bar.setSeekable(true);

    // Unknown & zero-length duration never divide by zero
    bar.onEnginePositionChanged(PlaybackPosition::create(1000ms, std::nullopt));
    REQUIRE(bar.normalizedPosition() == 0.0);
    REQUIRE(bar.totalTimeText() == "--:--");

    bar.onEnginePositionChanged(PlaybackPosition::create(1000ms, 0ms));
    REQUIRE(bar.normalizedPosition() == 0.0);
    REQUIRE(bar.totalTimeText() == "00:00");

    // Known 100s duration
    bar.onEnginePositionChanged(PlaybackPosition::create(20000ms, 100000ms));
    REQUIRE(std::abs(bar.normalizedPosition() - 0.2) < 1e-9);
    REQUIRE(bar.currentTimeText() == "00:20");
    REQUIRE(bar.totalTimeText() == "01:40");

    // Begin scrubbing to 50% -> engine updates must NOT overwrite thumb
    bar.beginScrub(0.5);
    REQUIRE(bar.isDragging());
    bar.onEnginePositionChanged(PlaybackPosition::create(22000ms, 100000ms));
    REQUIRE(bar.displayedPosition() == 50000ms);
    REQUIRE(bar.currentTimeText() == "00:50");

    // Throttled intermediate scrubs
    clock.advance(100);
    const auto first = bar.updateScrub(0.6);
    REQUIRE(first.has_value());
    REQUIRE(first->offset == 60000ms);

    clock.advance(50); // < 100ms throttle -> suppressed
    REQUIRE_FALSE(bar.updateScrub(0.65).has_value());

    clock.advance(60); // >= 100ms since last -> emitted
    REQUIRE(bar.updateScrub(0.7).has_value());

    // Final release emits single exact seek and clears dragging
    const auto finalSeek = bar.endScrub(0.8);
    REQUIRE_FALSE(bar.isDragging());
    REQUIRE(finalSeek.exact);
    REQUIRE(finalSeek.offset == 80000ms);
}

TEST_CASE(
    "PlaybackService::seek clamps known durations, queues during Loading, and supports live/Ended",
    "[app][seek]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;

    PlaybackService svc(engine, dispatcher, fs, logger);

    // Seeking in Idle returns InternalInvalidState
    Result<void> idleRes = Result<void>::ok();
    svc.seek(PlaybackSeekTarget{false, false, 1000ms}, [&](Result<void> r) { idleRes = r; });
    REQUIRE(idleRes.isErr());
    REQUIRE(idleRes.error().code == ErrorCode::InternalInvalidState);

    // Seeking during Loading queues the seek and executes upon completeLoad()
    for (const char* path : {"/syn/clip.mp4", "/syn/clip.mkv", "/syn/audio.flac"}) {
        engine.setScriptedDuration(60000ms);
        svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath(path).value()}, {});
        REQUIRE(svc.state() == PlaybackState::Loading);

        svc.seek(PlaybackSeekTarget{false, true, 15000ms},
                 [&](Result<void> r) { REQUIRE(r.isOk()); });
        engine.completeLoad();
        dispatcher.pumpAll();
        REQUIRE(svc.state() == PlaybackState::Playing);
        REQUIRE(svc.position().position == 15000ms);

        // Relative seek clamps to [0, duration]
        svc.seek(PlaybackSeekTarget{true, false, 100000ms},
                 [&](Result<void> r) { REQUIRE(r.isOk()); });
        REQUIRE(svc.position().position == 60000ms);

        svc.seek(PlaybackSeekTarget{true, false, -90000ms},
                 [&](Result<void> r) { REQUIRE(r.isOk()); });
        REQUIRE(svc.position().position == 0ms);

        svc.stop({});
        dispatcher.pumpAll();
    }

    // Seeking from Ended transitions back to Playing
    engine.setScriptedDuration(10000ms);
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/ended.mp4").value()}, {});
    engine.completeLoad();
    engine.emitEndOfFile();
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Ended);

    svc.seek(PlaybackSeekTarget{false, true, 2000ms}, [&](Result<void> r) { REQUIRE(r.isOk()); });
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Playing);
    REQUIRE(svc.position().position == 2000ms);

    // Live / unknown-duration stub passes seek through without clamping to 0
    engine.stop();
    svc.stop({});
    dispatcher.pumpAll();
    engine.setScriptedDuration(std::nullopt);
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/live.ts").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    svc.seek(PlaybackSeekTarget{false, false, 30000ms}, [&](Result<void> r) { REQUIRE(r.isOk()); });
    REQUIRE(svc.position().position == 30000ms);
}

TEST_CASE("PlaybackService clears queued and in-flight seeks on stop and reopen", "[app][seek]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;

    PlaybackService svc(engine, dispatcher, fs, logger);

    // 1. Stop during Loading cancels queued seek and returns to Idle
    engine.setScriptedDuration(60000ms);
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/stop_seek.mp4").value()}, {});
    REQUIRE(svc.state() == PlaybackState::Loading);

    svc.seek(PlaybackSeekTarget{false, true, 15000ms}, [&](Result<void> r) { REQUIRE(r.isOk()); });
    svc.stop([&](Result<void> r) { REQUIRE(r.isOk()); });
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Idle);
    REQUIRE(svc.position().position == 0ms);

    // 2. Reopen during Loading clears prior queued seek so new media starts at 0ms
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/first.mp4").value()}, {});
    const auto genA = svc.currentLoadGeneration();
    svc.seek(PlaybackSeekTarget{false, true, 20000ms}, [&](Result<void> r) { REQUIRE(r.isOk()); });

    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/second.mp4").value()}, {});
    const auto genB = svc.currentLoadGeneration();
    REQUIRE(genB > genA);

    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Playing);
    REQUIRE(svc.position().position == 0ms);

    // 3. Stale in-flight seek event from genA after reopen is ignored
    svc.onEngineEventForGeneration(genA, aurora::playback::events::PositionChanged{
                                             PlaybackPosition::create(25000ms, 60000ms)});
    dispatcher.pumpAll();
    REQUIRE(svc.position().position == 0ms);
}

TEST_CASE("PlaybackService::seek leaves state unchanged in Ended when engine seek fails",
          "[app][seek]") {
    struct FailingSeekEngine final : public aurora::playback::IPlaybackEngine {
        MockEngine inner;
        explicit FailingSeekEngine(aurora::app::concurrency::IDispatcher* d) : inner(nullptr, d) {}

        [[nodiscard]] PlaybackCapabilities capabilities() const noexcept override {
            return inner.capabilities();
        }
        Result<void> load(const MediaLocator& l, const aurora::playback::LoadOptions& o) override {
            return inner.load(l, o);
        }
        Result<void> play() override {
            return inner.play();
        }
        Result<void> pause() override {
            return inner.pause();
        }
        Result<void> stop() override {
            return inner.stop();
        }
        Result<void> seek(const aurora::playback::SeekRequest&) override {
            return Result<void>::err(
                makeError(ErrorCode::PlaybackSeekFailed, "error.playback.seek_failed"));
        }
        Result<void> setVolume(double v) override {
            return inner.setVolume(v);
        }
        Result<void> setMute(bool m) override {
            return inner.setMute(m);
        }
        Result<void> setSpeed(double s) override {
            return inner.setSpeed(s);
        }
        Result<void> selectTrack(TrackKind k, std::optional<std::int64_t> id) override {
            return inner.selectTrack(k, id);
        }
        Result<void> addExternalSubtitle(const MediaLocator& l) override {
            return inner.addExternalSubtitle(l);
        }
        Result<void> setAudioDelay(std::chrono::milliseconds d) override {
            return inner.setAudioDelay(d);
        }
        Result<void> setSubtitleDelay(std::chrono::milliseconds d) override {
            return inner.setSubtitleDelay(d);
        }
        [[nodiscard]] Result<aurora::playback::PropertyValue>
        getProperty(std::string_view n) const override {
            return inner.getProperty(n);
        }
        Result<void> setProperty(std::string_view n,
                                 const aurora::playback::PropertyValue& v) override {
            return inner.setProperty(n, v);
        }
        aurora::playback::SubscriptionId
        subscribe(aurora::playback::IEngineEventListener* l) override {
            return inner.subscribe(l);
        }
        void unsubscribe(aurora::playback::SubscriptionId id) override {
            inner.unsubscribe(id);
        }
        void shutdown() noexcept override {
            inner.shutdown();
        }
    };

    struct StateTracker final : public IPlaybackServiceObserver {
        std::vector<PlaybackState> states{};
        void onPlaybackStateChanged(PlaybackState st) override {
            states.push_back(st);
        }
        void onPlaybackPositionChanged(const PlaybackPosition&) override {}
        void onPlaybackError(const Error&) override {}
    };

    ManualDispatcher dispatcher;
    FailingSeekEngine engine(&dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);
    StateTracker observer;
    svc.addObserver(&observer);

    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/end.mp4").value()}, {});
    engine.inner.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Playing);

    engine.inner.emitEndOfFile(aurora::playback::EndOfFileReason::Natural);
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Ended);
    observer.states.clear();

    Result<void> seekRes = Result<void>::ok();
    svc.seek(PlaybackSeekTarget{false, true, 5000ms},
             [&](Result<void> r) { seekRes = std::move(r); });
    REQUIRE(seekRes.isErr());
    REQUIRE(seekRes.error().code == ErrorCode::PlaybackSeekFailed);
    REQUIRE(svc.state() == PlaybackState::Ended);
    REQUIRE(observer.states.empty());
}
