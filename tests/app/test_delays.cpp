#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "fakes/InMemoryAppFakes.hpp"
#include "support/MockEngine.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cstdint>
#include <limits>
#include <vector>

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

struct RecordingDelayObserver final : public IPlaybackServiceObserver {
    std::vector<std::int64_t> audioDelays{};
    std::vector<std::int64_t> subDelays{};

    void onPlaybackStateChanged(PlaybackState) override {}
    void onPlaybackPositionChanged(const PlaybackPosition&) override {}
    void onPlaybackError(const Error&) override {}
    void onPlaybackAudioDelayChanged(std::int64_t delayMs) override {
        audioDelays.push_back(delayMs);
    }
    void onPlaybackSubDelayChanged(std::int64_t delayMs) override {
        subDelays.push_back(delayMs);
    }
};

} // namespace

TEST_CASE("Audio and subtitle delays enforce +/-60s bounds and reject NaN/Inf/overflow",
          "[app][delays]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);

    // Exact bounds succeed
    REQUIRE(svc.setSubDelay(60000ms).isOk());
    REQUIRE(svc.subDelay() == 60000ms);
    // One step beyond +60s is rejected rather than clamped
    const auto overSub = svc.adjustSubDelay(PlaybackService::kDelayStepSmall);
    REQUIRE(overSub.isErr());
    REQUIRE(overSub.error().code == ErrorCode::ConfigurationInvalid);
    REQUIRE(svc.subDelay() == 60000ms);

    REQUIRE(svc.setSubDelay(-60000ms).isOk());
    const auto underSub = svc.adjustSubDelay(-PlaybackService::kDelayStepLarge);
    REQUIRE(underSub.isErr());
    REQUIRE(underSub.error().code == ErrorCode::ConfigurationInvalid);
    REQUIRE(svc.subDelay() == -60000ms);

    REQUIRE(svc.setAudioDelay(60001ms).isErr());
    REQUIRE(svc.setAudioDelay(-60001ms).isErr());
    REQUIRE(svc.audioDelay() == 0ms);

    // NaN / Inf / double overflow rejected
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    const double ninf = -std::numeric_limits<double>::infinity();
    for (const double bad : {nan, inf, ninf, 60.001, -60.001, 1e20}) {
        REQUIRE(svc.setSubDelaySeconds(bad).isErr());
        REQUIRE(svc.setAudioDelaySeconds(bad).isErr());
    }
}

TEST_CASE("Rapid repeated 50ms/100ms delay steps accumulate and reset cleanly", "[app][delays]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);
    RecordingDelayObserver obs;
    svc.addObserver(&obs);

    for (int i = 0; i < 5; ++i) {
        REQUIRE(svc.adjustSubDelay(PlaybackService::kDelayStepSmall).isOk()); // +50ms * 5 = +250ms
        REQUIRE(
            svc.adjustAudioDelay(-PlaybackService::kDelayStepLarge).isOk()); // -100ms * 5 = -500ms
    }
    dispatcher.pumpAll();
    REQUIRE(svc.subDelay() == 250ms);
    REQUIRE(svc.audioDelay() == -500ms);
    REQUIRE(engine.currentSubtitleDelay() == 250ms);
    REQUIRE(engine.currentAudioDelay() == -500ms);

    REQUIRE(svc.resetSubDelay().isOk());
    REQUIRE(svc.resetAudioDelay().isOk());
    dispatcher.pumpAll();
    REQUIRE(svc.subDelay() == 0ms);
    REQUIRE(svc.audioDelay() == 0ms);
    REQUIRE(obs.subDelays.back() == 0);
    REQUIRE(obs.audioDelays.back() == 0);
}

TEST_CASE(
    "Delays reapply after load and engine recreation, and reset on new file unless history enabled",
    "[app][delays]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    FakeSettingsStore store;
    PlaybackService svc(engine, dispatcher, fs, logger, &store);

    // Set delays before playback begins -> must reapply after first load
    REQUIRE(svc.setSubDelay(350ms).isOk());
    REQUIRE(svc.setAudioDelay(-150ms).isOk());
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/a.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();

    REQUIRE(svc.subDelay() == 350ms);
    REQUIRE(svc.audioDelay() == -150ms);
    REQUIRE(engine.currentSubtitleDelay() == 350ms);
    REQUIRE(engine.currentAudioDelay() == -150ms);

    // Simulate engine recreation: engine delays start at 0, reapply restores service delays
    engine.simulateRecreationReset();
    svc.reapplyDelaysAfterEngineRecreation();
    dispatcher.pumpAll();
    REQUIRE(engine.currentSubtitleDelay() == 350ms);
    REQUIRE(engine.currentAudioDelay() == -150ms);

    // History OFF: opening a new file resets delays to 0 and writes nothing to store
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/b.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.subDelay() == 0ms);
    REQUIRE(svc.audioDelay() == 0ms);

    // Enable history -> per-item delays persist and restore on reopen
    svc.setRecordHistoryEnabled(true);
    REQUIRE(svc.setSubDelay(500ms).isOk());
    REQUIRE(svc.setAudioDelay(200ms).isOk());
    dispatcher.pumpAll();
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/a.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.subDelay() == 0ms); // /syn/a.mkv had no persisted delay when history was off

    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/b.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.subDelay() == 500ms);
    REQUIRE(svc.audioDelay() == 200ms);
}

TEST_CASE(
    "Delay PropertyChanged echo suppression prevents feedback loop and handles in-flight stop race",
    "[app][delays]") {
    class StopDuringDelayEngine final : public aurora::playback::IPlaybackEngine {
      public:
        explicit StopDuringDelayEngine(aurora::app::concurrency::IDispatcher* dispatcher)
            : inner_(nullptr, dispatcher) {}

        PlaybackService* service{nullptr};
        bool stopOnDelay{false};

        PlaybackCapabilities capabilities() const noexcept override {
            return inner_.capabilities();
        }
        Result<void> load(const MediaLocator& l, const aurora::playback::LoadOptions& o) override {
            return inner_.load(l, o);
        }
        Result<void> play() override {
            return inner_.play();
        }
        Result<void> pause() override {
            return inner_.pause();
        }
        Result<void> stop() override {
            return inner_.stop();
        }
        Result<void> seek(const aurora::playback::SeekRequest& r) override {
            return inner_.seek(r);
        }
        Result<void> setVolume(double v) override {
            return inner_.setVolume(v);
        }
        Result<void> setMute(bool m) override {
            return inner_.setMute(m);
        }
        Result<void> setSpeed(double s) override {
            return inner_.setSpeed(s);
        }
        Result<void> selectTrack(TrackKind k, std::optional<std::int64_t> id) override {
            return inner_.selectTrack(k, id);
        }
        Result<void> addExternalSubtitle(const MediaLocator& l) override {
            return inner_.addExternalSubtitle(l);
        }
        Result<void> setAudioDelay(std::chrono::milliseconds d) override {
            const auto res = inner_.setAudioDelay(d);
            if (stopOnDelay && service != nullptr) {
                stopOnDelay = false;
                service->stop({});
            }
            return res;
        }
        Result<void> setSubtitleDelay(std::chrono::milliseconds d) override {
            return inner_.setSubtitleDelay(d);
        }
        Result<aurora::playback::PropertyValue> getProperty(std::string_view n) const override {
            return inner_.getProperty(n);
        }
        Result<void> setProperty(std::string_view n,
                                 const aurora::playback::PropertyValue& v) override {
            return inner_.setProperty(n, v);
        }
        aurora::playback::SubscriptionId
        subscribe(aurora::playback::IEngineEventListener* l) override {
            return inner_.subscribe(l);
        }
        void unsubscribe(aurora::playback::SubscriptionId id) override {
            inner_.unsubscribe(id);
        }
        void shutdown() noexcept override {
            inner_.shutdown();
        }
        void completeLoad() {
            inner_.completeLoad();
        }
        std::size_t setAudioDelayCount() const noexcept {
            return inner_.setAudioDelayCount();
        }
        std::size_t setSubDelayCount() const noexcept {
            return inner_.setSubDelayCount();
        }

      private:
        MockEngine inner_;
    };

    ManualDispatcher dispatcher;
    StopDuringDelayEngine engine(&dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);
    engine.service = &svc;

    const auto beforeA = engine.setAudioDelayCount();
    const auto beforeS = engine.setSubDelayCount();
    REQUIRE(svc.setAudioDelay(150ms).isOk());
    REQUIRE(svc.setSubDelay(-200ms).isOk());
    dispatcher.pumpAll();
    REQUIRE(engine.setAudioDelayCount() == beforeA + 1);
    REQUIRE(engine.setSubDelayCount() == beforeS + 1);

    // Race stop() while setAudioDelay() is in flight
    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/race.mkv").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();

    engine.stopOnDelay = true;
    const auto raceRes = svc.setAudioDelay(400ms);
    dispatcher.pumpAll();
    REQUIRE(raceRes.isErr());
    REQUIRE(svc.state() == PlaybackState::Idle);
}
