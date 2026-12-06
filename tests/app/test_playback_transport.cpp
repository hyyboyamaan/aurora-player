#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/app/storage/StdFileSystem.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "support/MockEngine.hpp"

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <string>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::concurrency;
using namespace aurora::app::playback;
using namespace aurora::app::storage;
using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::tests::playback;

namespace {

struct RecordingUiMirror final : public IPlaybackServiceObserver {
    PlaybackState uiState{PlaybackState::Idle};
    std::vector<PlaybackState> stateHistory{};
    std::vector<Error> errors{};

    void onPlaybackStateChanged(PlaybackState state) override {
        uiState = state;
        stateHistory.push_back(state);
    }
    void onPlaybackPositionChanged(const PlaybackPosition&) override {}
    void onPlaybackError(const Error& err) override {
        errors.push_back(err);
    }
};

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

TEST_CASE("PlaybackService drives open, play, pause, toggle, and stop with UI state parity",
          "[app][playback_transport]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    InMemoryLogger logger(LogLevel::Debug);

    PlaybackService svc(engine, dispatcher, fs, logger);
    RecordingUiMirror uiMirror;
    svc.addObserver(&uiMirror);

    const auto loc = MediaLocator::fromLocalPath("/synthetic/valid.mkv").value();
    bool openOk = false;
    svc.open(PlaybackOpenRequest{loc}, [&](Result<void> res) { openOk = res.isOk(); });
    REQUIRE(openOk);
    engine.completeLoad();
    dispatcher.pumpAll();

    REQUIRE(svc.state() == PlaybackState::Playing);
    REQUIRE(uiMirror.uiState == svc.state());

    // Pause + idempotent pause
    bool pauseOk = false;
    svc.pause([&](Result<void> res) { pauseOk = res.isOk(); });
    dispatcher.pumpAll();
    REQUIRE(pauseOk);
    REQUIRE(svc.state() == PlaybackState::Paused);
    REQUIRE(uiMirror.uiState == svc.state());

    svc.pause([&](Result<void> res) { REQUIRE(res.isOk()); });
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Paused);

    // Toggle back to Playing
    svc.togglePlayPause([&](Result<void> res) { REQUIRE(res.isOk()); });
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Playing);
    REQUIRE(uiMirror.uiState == svc.state());

    // Stop -> Idle
    svc.stop([&](Result<void> res) { REQUIRE(res.isOk()); });
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Idle);
    REQUIRE(uiMirror.uiState == svc.state());
}

TEST_CASE("PlaybackService handles missing, corrupt, and truncated fixtures with typed errors",
          "[app][playback_transport]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    StdFileSystem stdFs;
    InMemoryLogger logger(LogLevel::Debug);

    PlaybackService svc(engine, dispatcher, stdFs, logger);
    RecordingUiMirror uiMirror;
    svc.addObserver(&uiMirror);

    // 1. Missing file -> FileNotFound
    const auto missingLoc =
        MediaLocator::fromLocalPath("build/fixtures/does_not_exist.mp4").value();
    Result<void> missingRes = Result<void>::ok();
    svc.open(PlaybackOpenRequest{missingLoc}, [&](Result<void> res) { missingRes = res; });
    dispatcher.pumpAll();
    REQUIRE(missingRes.isErr());
    REQUIRE(missingRes.error().code == ErrorCode::FileNotFound);
    REQUIRE(svc.state() == PlaybackState::Error);
    REQUIRE(uiMirror.uiState == PlaybackState::Error);

    // 2. Corrupt and truncated fixtures (if generated in build/fixtures)
    const std::string corruptPath = "build/fixtures/zero_duration_corrupt.mp4";
    const std::string truncatedPath = "build/fixtures/truncated.mp4";
    if (stdFs.exists(corruptPath) && stdFs.exists(truncatedPath)) {
        engine.injectLoadFailure(
            makeError(ErrorCode::PlaybackOpenFailed, "error.playback.open_failed"));
        Result<void> corruptRes = Result<void>::ok();
        svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath(corruptPath).value()},
                 [&](Result<void> res) { corruptRes = res; });
        dispatcher.pumpAll();
        REQUIRE(corruptRes.isErr());
        REQUIRE(corruptRes.error().code == ErrorCode::PlaybackOpenFailed);

        engine.injectLoadFailure(
            makeError(ErrorCode::PlaybackOpenFailed, "error.playback.open_failed"));
        Result<void> truncRes = Result<void>::ok();
        svc.open(PlaybackOpenRequest{MediaLocator::fromLocalPath(truncatedPath).value()},
                 [&](Result<void> res) { truncRes = res; });
        dispatcher.pumpAll();
        REQUIRE(truncRes.isErr());
        REQUIRE(truncRes.error().code == ErrorCode::PlaybackOpenFailed);
    }
}

TEST_CASE("PlaybackService ignores stale events from superseded rapid reopens",
          "[app][playback_transport]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    AlwaysExistsFs fs;
    InMemoryLogger logger(LogLevel::Debug);

    PlaybackService svc(engine, dispatcher, fs, logger);
    RecordingUiMirror uiMirror;
    svc.addObserver(&uiMirror);

    const auto locA = MediaLocator::fromLocalPath("/synthetic/first.mkv").value();
    const auto locB = MediaLocator::fromLocalPath("/synthetic/second.mkv").value();

    svc.open(PlaybackOpenRequest{locA}, {});
    const auto genA = svc.currentLoadGeneration();

    svc.open(PlaybackOpenRequest{locB}, {});
    const auto genB = svc.currentLoadGeneration();
    REQUIRE(genB > genA);

    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Playing);

    // Inject stale Error event for genA -> must be ignored!
    svc.onEngineEventForGeneration(
        genA, aurora::playback::events::Error{
                  PlaybackError{.error = makeError(ErrorCode::PlaybackOpenFailed, "stale")}});
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Playing);
    REQUIRE(uiMirror.errors.empty());
}

namespace {

class ReentrantStubEngine final : public aurora::playback::IPlaybackEngine {
  public:
    aurora::domain::playback::PlaybackCapabilities capabilities() const noexcept override {
        return aurora::domain::playback::PlaybackCapabilities{
            aurora::domain::playback::PlaybackCapability::Seek};
    }
    aurora::domain::errors::Result<void> load(const MediaLocator&,
                                              const aurora::playback::LoadOptions&) override {
        if (listener_ != nullptr) {
            // Deliberately violate Slice 023 async delivery rule: re-enter listener synchronously
            listener_->onEngineEvent(aurora::playback::events::StateChanged{
                PlaybackState::Idle, PlaybackState::Playing});
        }
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> play() override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> pause() override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> stop() override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> seek(const aurora::playback::SeekRequest&) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> setVolume(double) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> setMute(bool) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> setSpeed(double) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> selectTrack(TrackKind,
                                                     std::optional<std::int64_t>) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> setAudioDelay(std::chrono::milliseconds) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> setSubtitleDelay(std::chrono::milliseconds) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> addExternalSubtitle(const MediaLocator&) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void>
    setProperty(std::string_view, const aurora::playback::PropertyValue&) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<aurora::playback::PropertyValue>
    getProperty(std::string_view) const override {
        return aurora::domain::errors::Result<aurora::playback::PropertyValue>::err(
            makeError(ErrorCode::InternalNotImplemented, "error.not_implemented"));
    }
    aurora::playback::SubscriptionId
    subscribe(aurora::playback::IEngineEventListener* listener) override {
        listener_ = listener;
        return 1;
    }
    void unsubscribe(aurora::playback::SubscriptionId) override {
        listener_ = nullptr;
    }
    void shutdown() noexcept override {}

  private:
    aurora::playback::IEngineEventListener* listener_{nullptr};
};

} // namespace

TEST_CASE("PlaybackService rejects re-entrant engine event delivery", "[app][playback_transport]") {
    ReentrantStubEngine engine;
    ManualDispatcher dispatcher;
    AlwaysExistsFs fs;
    InMemoryLogger logger(LogLevel::Debug);

    PlaybackService svc(engine, dispatcher, fs, logger);
    RecordingUiMirror uiMirror;
    svc.addObserver(&uiMirror);

    const auto loc = MediaLocator::fromLocalPath("/synthetic/reentrant.mkv").value();
    bool openOk = false;
    svc.open(PlaybackOpenRequest{loc}, [&](Result<void> res) { openOk = res.isOk(); });
    dispatcher.pumpAll();

    REQUIRE(openOk);
    REQUIRE(svc.reentrantDeliveryDetected());
    REQUIRE(svc.state() == PlaybackState::Loading);
    REQUIRE(uiMirror.errors.size() == 1);
    REQUIRE(uiMirror.errors.front().code == ErrorCode::InternalInvalidState);
    REQUIRE(uiMirror.errors.front().userMessageKey == "error.engine.reentrant_delivery");
}
