#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/AudioControlsModel.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "fakes/InMemoryAppFakes.hpp"
#include "support/MockEngine.hpp"

#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <limits>
#include <memory>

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

TEST_CASE("PlaybackService rejects NaN, Inf, and out-of-range volume and speed",
          "[app][audio_controls]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);

    REQUIRE(svc.setVolume(0.55).isOk());
    REQUIRE(svc.setSpeed(1.5).isOk());
    dispatcher.pumpAll();

    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    const double ninf = -std::numeric_limits<double>::infinity();

    for (const double badVol : {nan, inf, ninf, -0.01, -1.0, 1.01, 1.5}) {
        const auto res = svc.setVolume(badVol);
        REQUIRE(res.isErr());
        REQUIRE(res.error().code == ErrorCode::ConfigurationInvalid);
        REQUIRE(std::abs(svc.volume() - 0.55) < 1e-9);
    }

    for (const double badPct : {nan, inf, -1.0, 100.5, 150.0}) {
        const auto res = svc.setVolumePercent(badPct);
        REQUIRE(res.isErr());
        REQUIRE(res.error().code == ErrorCode::ConfigurationInvalid);
        REQUIRE(std::abs(svc.volume() - 0.55) < 1e-9);
    }

    for (const double badSpeed : {nan, inf, ninf, -1.0, 0.0, 0.24, 4.01, 8.0}) {
        const auto res = svc.setSpeed(badSpeed);
        REQUIRE(res.isErr());
        REQUIRE(res.error().code == ErrorCode::ConfigurationInvalid);
        REQUIRE(std::abs(svc.speed() - 1.5) < 1e-9);
    }

    // Exact boundary values succeed
    REQUIRE(svc.setVolume(0.0).isOk());
    REQUIRE(svc.setVolume(1.0).isOk());
    REQUIRE(svc.setVolumePercent(100.0).isOk());
    REQUIRE(svc.setSpeed(0.25).isOk());
    REQUIRE(svc.setSpeed(4.0).isOk());
}

TEST_CASE("Soft-boost is off by default and sets clipping warning when active",
          "[app][audio_controls]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);

    REQUIRE_FALSE(svc.softBoostEnabled());
    REQUIRE_FALSE(svc.clippingWarning());
    REQUIRE(svc.setVolume(1.25).isErr());

    REQUIRE(svc.setSoftBoostEnabled(true).isOk());
    REQUIRE(svc.softBoostEnabled());
    REQUIRE(svc.setVolume(1.25).isOk());
    REQUIRE(svc.clippingWarning());
    REQUIRE(svc.setVolumePercent(150.0).isOk());
    REQUIRE(svc.clippingWarning());
    REQUIRE(svc.setVolume(1.51).isErr());

    // Disabling soft-boost brings volume back into [0.0, 1.0] and clears clipping warning
    REQUIRE(svc.setSoftBoostEnabled(false).isOk());
    REQUIRE_FALSE(svc.softBoostEnabled());
    REQUIRE_FALSE(svc.clippingWarning());
    REQUIRE(std::abs(svc.volume() - 1.0) < 1e-9);
}

TEST_CASE("Mute restores exact prior volume and volume-while-muted does not unmute",
          "[app][audio_controls]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);

    REQUIRE(svc.setVolume(0.73).isOk());
    dispatcher.pumpAll();
    REQUIRE_FALSE(svc.isMuted());

    // Mute preserves 0.73
    REQUIRE(svc.setMute(true).isOk());
    dispatcher.pumpAll();
    REQUIRE(svc.isMuted());
    REQUIRE(std::abs(svc.volume() - 0.73) < 1e-9);

    // Unmute restores 0.73 exactly
    REQUIRE(svc.setMute(false).isOk());
    dispatcher.pumpAll();
    REQUIRE_FALSE(svc.isMuted());
    REQUIRE(std::abs(svc.volume() - 0.73) < 1e-9);
    REQUIRE(std::abs(engine.currentVolume() - 0.73) < 1e-9);

    // Changing volume while muted updates stored volume without unmuting
    REQUIRE(svc.setMute(true).isOk());
    REQUIRE(svc.setVolume(0.42).isOk());
    dispatcher.pumpAll();
    REQUIRE(svc.isMuted());
    REQUIRE(std::abs(svc.volume() - 0.42) < 1e-9);
    REQUIRE(engine.currentMuted());
    REQUIRE(std::abs(engine.currentVolume() - 0.42) < 1e-9);

    // Unmuting now restores 0.42
    REQUIRE(svc.setMute(false).isOk());
    dispatcher.pumpAll();
    REQUIRE_FALSE(svc.isMuted());
    REQUIRE(std::abs(engine.currentVolume() - 0.42) < 1e-9);
}

TEST_CASE("Discrete speed presets step cleanly within [0.25, 4.0]", "[app][audio_controls]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);

    REQUIRE(std::abs(svc.speed() - 1.0) < 1e-9);
    REQUIRE(svc.stepSpeed(1).isOk());
    REQUIRE(std::abs(svc.speed() - 1.25) < 1e-9);
    REQUIRE(svc.stepSpeed(-2).isOk());
    REQUIRE(std::abs(svc.speed() - 0.75) < 1e-9);
    REQUIRE(svc.stepSpeed(-10).isOk());
    REQUIRE(std::abs(svc.speed() - 0.25) < 1e-9);
    REQUIRE(svc.stepSpeed(20).isOk());
    REQUIRE(std::abs(svc.speed() - 4.0) < 1e-9);
}

TEST_CASE("Audio settings persist throttled via ISettingsStore and restore on start",
          "[app][audio_controls]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    FakeSettingsStore store;
    FakeAppClock clock;
    clock.advance(1000);

    {
        PlaybackService svc(engine, dispatcher, fs, logger, &store, &clock, 250);
        // First change at t=1000 flushes immediately (since lastSettingsSaveMs_ starts far in past)
        REQUIRE(svc.setVolume(0.60).isOk());
        REQUIRE(std::get<double>(store.get("playback.defaultVolume").value().value()) == 0.60);

        // Rapid changes within 250ms throttle window do NOT write intermediate values yet
        clock.advance(50);
        REQUIRE(svc.setVolume(0.65).isOk());
        clock.advance(50);
        REQUIRE(svc.setVolume(0.70).isOk());
        REQUIRE(svc.setMute(true).isOk());
        REQUIRE(svc.setSpeed(1.5).isOk());
        REQUIRE(std::get<double>(store.get("playback.defaultVolume").value().value()) == 0.60);

        // Advancing past 250ms flushes final values on next change (or flushSettings)
        clock.advance(200);
        svc.flushSettings();
        REQUIRE(std::abs(std::get<double>(store.get("playback.defaultVolume").value().value()) -
                         0.70) < 1e-9);
        REQUIRE(std::get<bool>(store.get("playback.muted").value().value()) == true);
        REQUIRE(std::abs(std::get<double>(store.get("playback.defaultSpeed").value().value()) -
                         1.5) < 1e-9);
    }

    // Load-on-start into a fresh PlaybackService + MockEngine
    MockEngine engine2(nullptr, &dispatcher);
    PlaybackService svc2(engine2, dispatcher, fs, logger, &store, &clock, 250);
    dispatcher.pumpAll();
    REQUIRE(std::abs(svc2.volume() - 0.70) < 1e-9);
    REQUIRE(svc2.isMuted());
    REQUIRE(std::abs(svc2.speed() - 1.5) < 1e-9);
    REQUIRE(std::abs(engine2.currentVolume() - 0.70) < 1e-9);
    REQUIRE(engine2.currentMuted());
    REQUIRE(std::abs(engine2.currentSpeed() - 1.5) < 1e-9);
}

TEST_CASE("Round-trip UI -> service -> engine -> PropertyChanged -> UI has zero feedback loop",
          "[app][audio_controls]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    FakeAppClock clock;
    clock.advance(1000);

    PlaybackService svc(engine, dispatcher, fs, logger);
    AudioControlsModel model(&clock, 50);
    svc.addObserver(&model);
    model.syncFromService(svc);

    const auto beforeVolCalls = engine.setVolumeCount();
    const auto beforeMuteCalls = engine.setMuteCount();
    const auto beforeSpeedCalls = engine.setSpeedCount();

    REQUIRE(model.commitVolumeSlider(0.65, svc).isOk());
    REQUIRE(svc.setMute(true).isOk());
    REQUIRE(model.commitSpeedSlider(1.25, svc).isOk());
    dispatcher.pumpAll();

    // Echoed PropertyChanged events must NOT trigger a second set* call into the engine
    REQUIRE(engine.setVolumeCount() == beforeVolCalls + 1);
    REQUIRE(engine.setMuteCount() == beforeMuteCalls + 1);
    REQUIRE(engine.setSpeedCount() == beforeSpeedCalls + 1);
    REQUIRE(std::abs(model.volume01() - 0.65) < 1e-9);
    REQUIRE(model.muted());
    REQUIRE(std::abs(model.speed() - 1.25) < 1e-9);

    // Engine-initiated PropertyChanged updates service and UI model without calling set*
    REQUIRE(engine.setProperty("volume", 0.80).isOk());
    dispatcher.pumpAll();
    REQUIRE(std::abs(svc.volume() - 0.80) < 1e-9);
    REQUIRE(std::abs(model.volume01() - 0.80) < 1e-9);
    REQUIRE(engine.setVolumeCount() == beforeVolCalls + 1);

    svc.removeObserver(&model);
}

TEST_CASE("Rapid slider moves debounce with test clock and final value always wins",
          "[app][audio_controls]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    FakeAppClock clock;
    clock.advance(1000);

    PlaybackService svc(engine, dispatcher, fs, logger);
    AudioControlsModel model(&clock, 50);
    svc.addObserver(&model);

    // 10 moves at 10ms intervals (0..90ms): only t=1000 and t=1050 should hit engine
    for (int i = 0; i < 10; ++i) {
        const double v = 0.1 + 0.08 * static_cast<double>(i);
        REQUIRE(model.onVolumeSliderMoved(v, svc).isOk());
        clock.advance(10);
    }
    REQUIRE(engine.setVolumeCount() <= 2);
    REQUIRE(model.hasPendingVolume());

    // Final release/flush delivers the final value (0.88)
    REQUIRE(model.commitVolumeSlider(0.88, svc).isOk());
    dispatcher.pumpAll();
    REQUIRE(std::abs(engine.currentVolume() - 0.88) < 1e-9);
    REQUIRE(std::abs(svc.volume() - 0.88) < 1e-9);
    REQUIRE_FALSE(model.hasPendingVolume());

    svc.removeObserver(&model);
}

TEST_CASE("Pitch correction is capability-gated and disabled in UI model when unsupported",
          "[app][audio_controls]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    engine.setCapabilities(
        PlaybackCapabilities::allMvpDesktop().without(PlaybackCapability::PitchCorrection));
    AlwaysExistsFs fs;
    NullLogger logger;

    PlaybackService svc(engine, dispatcher, fs, logger);
    AudioControlsModel model;
    model.syncFromService(svc);

    REQUIRE_FALSE(svc.isPitchCorrectionSupported());
    REQUIRE_FALSE(model.pitchToggleEnabled());
    REQUIRE_FALSE(model.pitchCorrectionEnabled());

    const auto errRes = svc.setPitchCorrectionEnabled(true);
    REQUIRE(errRes.isErr());
    REQUIRE(errRes.error().code == ErrorCode::InternalInvalidState);

    // Enable capability -> supported and toggleable
    engine.setCapabilities(PlaybackCapabilities::allMvpDesktop());
    model.onCapabilitiesChanged(engine.capabilities());
    REQUIRE(svc.isPitchCorrectionSupported());
    REQUIRE(model.pitchToggleEnabled());
    REQUIRE(svc.setPitchCorrectionEnabled(false).isOk());
    dispatcher.pumpAll();
    REQUIRE_FALSE(svc.pitchCorrectionEnabled());
}

TEST_CASE("Stop or reopen during in-flight volume/speed set does not deadlock or corrupt state",
          "[app][audio_controls]") {
    // Engine wrapper that triggers PlaybackService::stop() while setVolume() is in flight
    class ReentrantStopEngine final : public aurora::playback::IPlaybackEngine {
      public:
        explicit ReentrantStopEngine(aurora::app::concurrency::IDispatcher* dispatcher)
            : inner_(nullptr, dispatcher) {}

        PlaybackService* service{nullptr};
        bool triggerStopOnSetVolume{false};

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
            const auto res = inner_.setVolume(v);
            if (triggerStopOnSetVolume && service != nullptr) {
                triggerStopOnSetVolume = false;
                service->stop({});
            }
            return res;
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
            return inner_.setAudioDelay(d);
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

      private:
        MockEngine inner_;
    };

    ManualDispatcher dispatcher;
    ReentrantStopEngine engine(&dispatcher);
    AlwaysExistsFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);
    engine.service = &svc;

    svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath("/syn/audio.mp4").value()}, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Playing);

    engine.triggerStopOnSetVolume = true;
    REQUIRE(svc.setVolume(0.50).isOk());
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Idle);
    REQUIRE(std::abs(svc.volume() - 0.50) < 1e-9);
}
