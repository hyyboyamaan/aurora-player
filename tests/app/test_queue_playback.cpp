#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "support/MockEngine.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <set>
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
using namespace aurora::domain::queue;
using namespace aurora::tests::playback;
using namespace std::chrono_literals;

namespace {

class SelectiveFs final : public IFileSystem {
  public:
    std::set<std::string> missingPaths{};

    bool exists(std::string_view path) const noexcept override {
        return missingPaths.find(std::string(path)) == missingPaths.end();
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

struct RecordingQueueObs final : public IPlaybackServiceObserver {
    std::vector<Error> errors{};
    PlaybackState lastState{PlaybackState::Idle};

    void onPlaybackStateChanged(PlaybackState st) override {
        lastState = st;
    }
    void onPlaybackPositionChanged(const PlaybackPosition&) override {}
    void onPlaybackError(const Error& err) override {
        errors.push_back(err);
    }
};

MediaItem makeItem(std::string id, std::string path) {
    return MediaItem::create(std::move(id), MediaLocator::fromLocalPath(path).value(), "Test Item")
        .value();
}

} // namespace

TEST_CASE("Three-item queue plays through and obeys Repeat Off/One/All and non-EOF guards",
          "[app][queue_playback]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    SelectiveFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);

    REQUIRE_FALSE(svc.isGaplessSupported()); // Capability flag false by default

    REQUIRE(svc.enqueue(makeItem("1", "/syn/one.mkv")).isOk());
    REQUIRE(svc.enqueue(makeItem("2", "/syn/two.mkv")).isOk());
    REQUIRE(svc.enqueue(makeItem("3", "/syn/three.mkv")).isOk());

    // RepeatMode::Off: 0 -> 1 -> 2 -> Ended
    svc.setRepeatMode(RepeatMode::Off);
    svc.openCurrentQueueItem({});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.queue().currentIndex() == 0);
    REQUIRE(svc.state() == PlaybackState::Playing);

    engine.emitEndOfFile(aurora::playback::EndOfFileReason::Natural);
    dispatcher.pumpAll();
    REQUIRE(svc.queue().currentIndex() == 1);
    engine.completeLoad();
    dispatcher.pumpAll();

    engine.emitEndOfFile(aurora::playback::EndOfFileReason::Natural);
    dispatcher.pumpAll();
    REQUIRE(svc.queue().currentIndex() == 2);
    engine.completeLoad();
    dispatcher.pumpAll();

    // aurora::playback::EndOfFileReason::Stopped must NOT auto-advance
    svc.setRepeatMode(RepeatMode::All);
    engine.emitEndOfFile(aurora::playback::EndOfFileReason::Stopped);
    dispatcher.pumpAll();
    REQUIRE(svc.queue().currentIndex() == 2);
    REQUIRE(svc.state() == PlaybackState::Ended);

    // RepeatMode::All wraps 2 -> 0 on Natural EOF
    svc.playQueueIndex(2, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    engine.emitEndOfFile(aurora::playback::EndOfFileReason::Natural);
    dispatcher.pumpAll();
    REQUIRE(svc.queue().currentIndex() == 0);
    engine.completeLoad();
    dispatcher.pumpAll();

    // RepeatMode::One with Seek capability restarts in place without reloading
    svc.setRepeatMode(RepeatMode::One);
    const auto genBeforeSeekRepeat = svc.currentLoadGeneration();
    engine.emitEndOfFile(aurora::playback::EndOfFileReason::Natural);
    dispatcher.pumpAll();
    REQUIRE(svc.queue().currentIndex() == 0);
    REQUIRE(svc.currentLoadGeneration() == genBeforeSeekRepeat);

    // RepeatMode::One without Seek capability reloads the current item
    engine.setCapabilities(PlaybackCapabilities::allMvpDesktop().without(PlaybackCapability::Seek));
    engine.emitEndOfFile(aurora::playback::EndOfFileReason::Natural);
    dispatcher.pumpAll();
    REQUIRE(svc.queue().currentIndex() == 0);
    REQUIRE(svc.currentLoadGeneration() > genBeforeSeekRepeat);
}

TEST_CASE("Queue error policy skips single failed item and terminates all-error queue",
          "[app][queue_playback]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    SelectiveFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);
    RecordingQueueObs obs;
    svc.addObserver(&obs);

    fs.missingPaths.insert("/syn/bad1.mkv");
    fs.missingPaths.insert("/syn/bad2.mkv");

    // 1. Single failed item is skipped to valid item 2
    REQUIRE(svc.enqueue(makeItem("1", "/syn/bad1.mkv")).isOk());
    REQUIRE(svc.enqueue(makeItem("2", "/syn/good.mkv")).isOk());
    svc.openCurrentQueueItem({});
    dispatcher.pumpAll();
    REQUIRE(svc.queue().currentIndex() == 1);
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Playing);
    REQUIRE_FALSE(obs.errors.empty());

    // 2. All-error queue terminates after one full pass
    svc.clearQueue();
    dispatcher.pumpAll();
    obs.errors.clear();
    fs.missingPaths.insert("/syn/bad3.mkv");
    REQUIRE(svc.enqueue(makeItem("a", "/syn/bad1.mkv")).isOk());
    REQUIRE(svc.enqueue(makeItem("b", "/syn/bad2.mkv")).isOk());
    REQUIRE(svc.enqueue(makeItem("c", "/syn/bad3.mkv")).isOk());

    svc.setRepeatMode(RepeatMode::All);
    svc.openCurrentQueueItem({});
    dispatcher.pumpAll();
    REQUIRE(svc.state() == PlaybackState::Error);
    REQUIRE(obs.errors.back().userMessageKey == "error.queue.all_items_failed");
}

TEST_CASE("Queue mutations during playback and stale EndOfFile are handled safely",
          "[app][queue_playback]") {
    ManualDispatcher dispatcher;
    MockEngine engine(nullptr, &dispatcher);
    SelectiveFs fs;
    NullLogger logger;
    PlaybackService svc(engine, dispatcher, fs, logger);

    REQUIRE(svc.enqueue(makeItem("1", "/syn/one.mkv")).isOk());
    REQUIRE(svc.enqueue(makeItem("2", "/syn/two.mkv")).isOk());
    REQUIRE(svc.enqueue(makeItem("3", "/syn/three.mkv")).isOk());

    svc.playQueueIndex(0, {});
    const auto gen1 = svc.currentLoadGeneration();
    engine.completeLoad();
    dispatcher.pumpAll();

    // Jump to item 3 -> stale EndOfFile from item 1 (gen1) must be ignored
    svc.playQueueIndex(2, {});
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.queue().currentIndex() == 2);

    svc.onEngineEventForGeneration(
        gen1, aurora::playback::events::EndOfFile{aurora::playback::EndOfFileReason::Natural});
    dispatcher.pumpAll();
    REQUIRE(svc.queue().currentIndex() == 2);
    REQUIRE(svc.state() == PlaybackState::Playing);

    // Move current item (2 -> 0) preserves current item identity
    REQUIRE(svc.moveQueueItem(2, 0).isOk());
    REQUIRE(svc.queue().currentIndex() == 0);
    REQUIRE(svc.queue().currentEntry()->item.id() == "3");

    // Removing current item advances to the new item at index 0
    REQUIRE(svc.removeFromQueue(0).isOk());
    engine.completeLoad();
    dispatcher.pumpAll();
    REQUIRE(svc.queue().size() == 2);
    REQUIRE(svc.queue().currentIndex() == 0);
    REQUIRE(svc.state() == PlaybackState::Playing);

    // Clearing queue stops playback
    svc.clearQueue();
    dispatcher.pumpAll();
    REQUIRE(svc.queue().empty());
    REQUIRE(svc.state() == PlaybackState::Idle);
}
