#include "aurora/app/composition/AppComposition.hpp"
#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "fakes/InMemoryAppFakes.hpp"
#include "support/MockEngine.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <memory>
#include <string>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::composition;
using namespace aurora::app::concurrency;
using namespace aurora::domain::logging;
using namespace aurora::domain::media;
using namespace aurora::playback;
using namespace aurora::tests::app;
using namespace aurora::tests::playback;
using namespace std::chrono_literals;

namespace {

struct LifecycleTracker {
    int liveCount{0};
    std::vector<std::string> destroyedOrder;
};

template <typename Base, typename Impl> class TrackedWrapper final : public Base {
  public:
    template <typename... Args>
    TrackedWrapper(LifecycleTracker& tracker, std::string name, Args&&... args)
        : tracker_(tracker), name_(std::move(name)), impl_(std::forward<Args>(args)...) {
        ++tracker_.liveCount;
    }

    ~TrackedWrapper() override {
        --tracker_.liveCount;
        tracker_.destroyedOrder.push_back(name_);
    }

    Impl& inner() noexcept {
        return impl_;
    }
    const Impl& inner() const noexcept {
        return impl_;
    }

  private:
    LifecycleTracker& tracker_;
    std::string name_;
    Impl impl_;
};

// Specialization helpers forwarding virtual calls are verbose; instead track via
// lightweight RAII probes owned alongside or inside a thin test composition helper.
struct TestRig {
    FakeClock engineClock;
    std::unique_ptr<AppComposition> app;
};

class TrackedSettingsStore final : public ISettingsStore {
  public:
    explicit TrackedSettingsStore(LifecycleTracker& t) : tracker_(t) {
        ++tracker_.liveCount;
    }
    ~TrackedSettingsStore() override {
        --tracker_.liveCount;
        tracker_.destroyedOrder.push_back("settingsStore");
    }
    aurora::domain::errors::Result<std::optional<SettingValue>>
    get(std::string_view k) const override {
        return inner_.get(k);
    }
    aurora::domain::errors::Result<void> set(std::string_view k, const SettingValue& v) override {
        return inner_.set(k, v);
    }
    aurora::domain::errors::Result<void> remove(std::string_view k) override {
        return inner_.remove(k);
    }
    bool contains(std::string_view k) const override {
        return inner_.contains(k);
    }

  private:
    LifecycleTracker& tracker_;
    FakeSettingsStore inner_;
};

class TrackedLogger final : public ILogger {
  public:
    explicit TrackedLogger(LifecycleTracker& t) : tracker_(t) {
        ++tracker_.liveCount;
    }
    ~TrackedLogger() override {
        --tracker_.liveCount;
        tracker_.destroyedOrder.push_back("logger");
    }
    LogLevel minLevel() const noexcept override {
        return inner_.minLevel();
    }
    void log(LogLevel l, std::string_view c, std::string_view m, std::vector<LogField> f) override {
        inner_.log(l, c, m, std::move(f));
    }

  private:
    LifecycleTracker& tracker_;
    InMemoryLogger inner_;
};

class TrackedMockEngine final : public IPlaybackEngine {
  public:
    TrackedMockEngine(LifecycleTracker& t, FakeClock* clk) : tracker_(t), inner_(clk) {
        ++tracker_.liveCount;
    }
    ~TrackedMockEngine() override {
        --tracker_.liveCount;
        tracker_.destroyedOrder.push_back("engine");
    }
    aurora::domain::playback::PlaybackCapabilities capabilities() const noexcept override {
        return inner_.capabilities();
    }
    aurora::domain::errors::Result<void> load(const MediaLocator& l,
                                              const LoadOptions& o) override {
        return inner_.load(l, o);
    }
    aurora::domain::errors::Result<void> play() override {
        return inner_.play();
    }
    aurora::domain::errors::Result<void> pause() override {
        return inner_.pause();
    }
    aurora::domain::errors::Result<void> stop() override {
        return inner_.stop();
    }
    aurora::domain::errors::Result<void> seek(const SeekRequest& r) override {
        return inner_.seek(r);
    }
    aurora::domain::errors::Result<void> setVolume(double v) override {
        return inner_.setVolume(v);
    }
    aurora::domain::errors::Result<void> setMute(bool m) override {
        return inner_.setMute(m);
    }
    aurora::domain::errors::Result<void> setSpeed(double s) override {
        return inner_.setSpeed(s);
    }
    aurora::domain::errors::Result<void> selectTrack(aurora::domain::playback::TrackKind k,
                                                     std::optional<std::int64_t> id) override {
        return inner_.selectTrack(k, id);
    }
    aurora::domain::errors::Result<void> addExternalSubtitle(const MediaLocator& l) override {
        return inner_.addExternalSubtitle(l);
    }
    aurora::domain::errors::Result<void> setAudioDelay(std::chrono::milliseconds d) override {
        return inner_.setAudioDelay(d);
    }
    aurora::domain::errors::Result<void> setSubtitleDelay(std::chrono::milliseconds d) override {
        return inner_.setSubtitleDelay(d);
    }
    aurora::domain::errors::Result<PropertyValue> getProperty(std::string_view n) const override {
        return inner_.getProperty(n);
    }
    aurora::domain::errors::Result<void> setProperty(std::string_view n,
                                                     const PropertyValue& v) override {
        return inner_.setProperty(n, v);
    }
    SubscriptionId subscribe(IEngineEventListener* l) override {
        return inner_.subscribe(l);
    }
    void unsubscribe(SubscriptionId id) override {
        inner_.unsubscribe(id);
    }
    void shutdown() noexcept override {
        inner_.shutdown();
    }
    void completeLoad() {
        inner_.completeLoad();
    }

  private:
    LifecycleTracker& tracker_;
    MockEngine inner_;
};

class NullFs final : public storage::IFileSystem {
  public:
    bool exists(std::string_view) const noexcept override {
        return false;
    }
    aurora::domain::errors::Result<void> ensureDirectory(std::string_view) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<std::string> readFile(std::string_view) const override {
        return aurora::domain::errors::Result<std::string>::ok({});
    }
    aurora::domain::errors::Result<void> writeTempAndSync(std::string_view,
                                                          std::string_view) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> renameFile(std::string_view, std::string_view) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> copyFile(std::string_view, std::string_view) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> removeFile(std::string_view) override {
        return aurora::domain::errors::Result<void>::ok();
    }
    aurora::domain::errors::Result<void> removeDirectoryRecursive(std::string_view) override {
        return aurora::domain::errors::Result<void>::ok();
    }
};

TestRig createTestComposition(LifecycleTracker& tracker) {
    TestRig rig;
    AppComposition::Dependencies deps;
    deps.logger = std::make_unique<TrackedLogger>(tracker);
    deps.fileSystem = std::make_unique<NullFs>();
    deps.clock = std::make_unique<FakeAppClock>();
    deps.platformInfo = std::make_unique<FakePlatformInfo>();
    deps.dispatcher = std::make_unique<ManualDispatcher>();
    deps.settingsStore = std::make_unique<TrackedSettingsStore>(tracker);
    deps.engine = std::make_unique<TrackedMockEngine>(tracker, &rig.engineClock);
    rig.app = std::make_unique<AppComposition>(std::move(deps));
    return rig;
}

} // namespace

TEST_CASE(
    "AppComposition composes with fakes, runs session, and tears down in order with zero leaks",
    "[app][composition]") {
    LifecycleTracker tracker;
    auto rig = createTestComposition(tracker);
    REQUIRE(tracker.liveCount == 3);

    // Simulated session
    auto loc = MediaLocator::fromLocalPath("/synthetic/movie.mkv").value();
    REQUIRE(rig.app->engine().load(loc).isOk());
    static_cast<TrackedMockEngine&>(rig.app->engine()).completeLoad();
    REQUIRE(rig.app->engine()
                .seek(SeekRequest{SeekMode::Absolute, SeekPrecision::Keyframe, 1000ms})
                .isOk());
    REQUIRE(rig.app->settingsStore().set("playback.defaultVolume", 0.6).isOk());

    // Deterministic shutdown
    rig.app->shutdown();
    REQUIRE(rig.app->isShutDown());
    REQUIRE(tracker.liveCount == 0);

    const std::vector<std::string> expectedOrder{"engine", "settingsStore", "logger"};
    REQUIRE(tracker.destroyedOrder == expectedOrder);
}

TEST_CASE("AppComposition::createDefault constructs and shuts down cleanly", "[app][composition]") {
    auto app = AppComposition::createDefault();
    REQUIRE(app != nullptr);
    REQUIRE_FALSE(app->isShutDown());
    REQUIRE(app->engine().stop().isOk());
    app->shutdown();
    app->shutdown(); // idempotent
    REQUIRE(app->isShutDown());
}
