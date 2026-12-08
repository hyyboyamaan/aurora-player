#pragma once

#include "aurora/playback/IPlaybackEngine.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <functional>
#include <memory>
#include <vector>

namespace aurora::tests::playback {

struct PropertyProbe {
    std::string name{};
    aurora::playback::PropertyValue value{false};
};

struct EngineContractConfig {
    std::function<std::unique_ptr<aurora::playback::IPlaybackEngine>()> createEngine;
    aurora::domain::media::MediaLocator validLocator;
    std::function<void(aurora::playback::IPlaybackEngine&)> driveLoadToReady;
    std::function<void(aurora::playback::IPlaybackEngine&)> driveToEnded{};
    std::function<void(aurora::playback::IPlaybackEngine&)> drainEvents{};
    std::vector<PropertyProbe> propertyProbes{};
};

struct RecordingEventListener final : public aurora::playback::IEngineEventListener {
    std::vector<aurora::playback::EngineEvent> events;

    void onEngineEvent(const aurora::playback::EngineEvent& event) override {
        events.push_back(event);
    }

    [[nodiscard]] std::vector<aurora::domain::playback::PlaybackState> stateTransitions() const {
        std::vector<aurora::domain::playback::PlaybackState> states;
        for (const auto& ev : events) {
            if (const auto* sc = std::get_if<aurora::playback::events::StateChanged>(&ev)) {
                states.push_back(sc->current);
            }
        }
        return states;
    }
};

inline void runEngineContractSuite(const EngineContractConfig& cfg) {
    using namespace aurora::domain::errors;
    using namespace aurora::domain::playback;
    using namespace aurora::playback;
    using namespace std::chrono_literals;

    // 1. Idle state contract
    {
        auto engine = cfg.createEngine();
        REQUIRE(engine != nullptr);
        REQUIRE(engine->stop().isOk()); // idempotent in Idle
        REQUIRE(engine->play().isErr());
        REQUIRE(engine->play().error().code == ErrorCode::InternalInvalidState);
        REQUIRE(engine->pause().isErr());
        REQUIRE(engine->pause().error().code == ErrorCode::InternalInvalidState);
        REQUIRE(engine->seek(SeekRequest{}).isErr());
        REQUIRE(engine->selectTrack(TrackKind::Audio, 1).isErr());
        engine->shutdown();
    }

    // 2. Load -> Ready -> Pause -> Play -> Seek -> Stop lifecycle and event ordering
    {
        auto engine = cfg.createEngine();
        RecordingEventListener listener;
        const auto subId = engine->subscribe(&listener);
        REQUIRE(subId != 0);

        REQUIRE(engine->load(cfg.validLocator).isOk());
        if (cfg.drainEvents) {
            cfg.drainEvents(*engine);
        }
        if (cfg.driveLoadToReady) {
            cfg.driveLoadToReady(*engine);
        }
        if (cfg.drainEvents) {
            cfg.drainEvents(*engine);
        }

        REQUIRE(engine->pause().isOk());
        REQUIRE(engine->pause().isOk()); // idempotent in Paused
        REQUIRE(engine->play().isOk());
        REQUIRE(engine->play().isOk()); // idempotent in Playing

        if (engine->capabilities().has(PlaybackCapability::Seek)) {
            REQUIRE(engine->seek(SeekRequest{SeekMode::Absolute, SeekPrecision::Keyframe, 1000ms})
                        .isOk());
        }

        REQUIRE(engine->setVolume(0.75).isOk());
        REQUIRE(engine->setMute(true).isOk());
        REQUIRE(engine->setSpeed(1.25).isOk());
        REQUIRE(engine->setAudioDelay(50ms).isOk());
        REQUIRE(engine->setSubtitleDelay(-50ms).isOk());

        std::vector<PropertyProbe> probes = cfg.propertyProbes;
        if (probes.empty()) {
            probes.push_back(PropertyProbe{"aurora.test_prop", PropertyValue{true}});
        }
        for (const auto& probe : probes) {
            REQUIRE(engine->setProperty(probe.name, probe.value).isOk());
            const auto prop = engine->getProperty(probe.name);
            REQUIRE(prop.isOk());
            REQUIRE(prop.value().index() == probe.value.index());
            REQUIRE(prop.value() == probe.value);
        }
        REQUIRE(engine->getProperty("nonexistent.property.key").isErr());

        REQUIRE(engine->stop().isOk());
        if (cfg.drainEvents) {
            cfg.drainEvents(*engine);
        }

        const auto states = listener.stateTransitions();
        REQUIRE(states.size() >= 4);
        REQUIRE(states.front() == PlaybackState::Loading);
        REQUIRE(states.back() == PlaybackState::Idle);

        engine->unsubscribe(subId);
        engine->shutdown();
    }

    // 2b. Seek from Ended resumes playback
    if (cfg.driveToEnded) {
        auto engine = cfg.createEngine();
        RecordingEventListener listener;
        const auto subId = engine->subscribe(&listener);
        REQUIRE(engine->load(cfg.validLocator).isOk());
        if (cfg.drainEvents) {
            cfg.drainEvents(*engine);
        }
        if (cfg.driveLoadToReady) {
            cfg.driveLoadToReady(*engine);
        }
        if (cfg.drainEvents) {
            cfg.drainEvents(*engine);
        }
        cfg.driveToEnded(*engine);
        if (cfg.drainEvents) {
            cfg.drainEvents(*engine);
        }
        REQUIRE_FALSE(listener.stateTransitions().empty());
        REQUIRE(listener.stateTransitions().back() == PlaybackState::Ended);

        const auto seekRes = engine->seek(SeekRequest{
            SeekMode::Absolute,
            SeekPrecision::Keyframe,
            250ms,
        });
        REQUIRE(seekRes.isOk());
        if (cfg.driveLoadToReady) {
            cfg.driveLoadToReady(*engine);
        }
        if (cfg.drainEvents) {
            cfg.drainEvents(*engine);
        }
        REQUIRE(listener.stateTransitions().back() == PlaybackState::Playing);

        engine->unsubscribe(subId);
        engine->shutdown();
    }

    // 3. Shutdown idempotency & post-shutdown safety (defined error, never UB)
    {
        auto engine = cfg.createEngine();
        engine->shutdown();
        engine->shutdown(); // idempotent

        const auto loadRes = engine->load(cfg.validLocator);
        REQUIRE(loadRes.isErr());
        REQUIRE(loadRes.error().code == ErrorCode::InternalInvalidState);

        REQUIRE(engine->play().error().code == ErrorCode::InternalInvalidState);
        REQUIRE(engine->pause().error().code == ErrorCode::InternalInvalidState);
        REQUIRE(engine->stop().error().code == ErrorCode::InternalInvalidState);
        REQUIRE(engine->seek(SeekRequest{}).error().code == ErrorCode::InternalInvalidState);
        REQUIRE(engine->setVolume(0.5).error().code == ErrorCode::InternalInvalidState);
        REQUIRE(engine->setMute(false).error().code == ErrorCode::InternalInvalidState);
        REQUIRE(engine->setSpeed(1.0).error().code == ErrorCode::InternalInvalidState);
        REQUIRE(engine->getProperty("pause").error().code == ErrorCode::InternalInvalidState);
        REQUIRE(engine->setProperty("pause", false).error().code ==
                ErrorCode::InternalInvalidState);
    }
}

} // namespace aurora::tests::playback
