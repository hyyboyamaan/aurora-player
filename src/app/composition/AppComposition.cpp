#include "aurora/app/composition/AppComposition.hpp"

#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/storage/JsonSettingsStore.hpp"
#include "aurora/app/storage/StdFileSystem.hpp"
#include "aurora/domain/logging/LogSinks.hpp"

#include <chrono>
#include <utility>

namespace aurora::app::composition {

namespace {

class SystemClock final : public IClock {
  public:
    std::int64_t nowEpochMs() const noexcept override {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::system_clock::now().time_since_epoch())
            .count();
    }

    std::int64_t steadyNowMs() const noexcept override {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }
};

class HostPlatformInfo final : public IPlatformInfo {
  public:
    std::string_view osName() const noexcept override {
#if defined(_WIN32)
        return "windows";
#elif defined(__APPLE__)
        return "macos";
#elif defined(__ANDROID__)
        return "android";
#else
        return "linux";
#endif
    }

    bool isMobile() const noexcept override {
#if defined(__ANDROID__)
        return true;
#else
        return false;
#endif
    }

    bool supportsSystemMediaKeys() const noexcept override {
        return true;
    }
    bool supportsHardwareDecode() const noexcept override {
        return true;
    }
};

/// Minimal placeholder engine until Slice 031 (libmpv adapter).
class PlaceholderEngine final : public playback::IPlaybackEngine {
  public:
    domain::playback::PlaybackCapabilities capabilities() const noexcept override {
        return domain::playback::PlaybackCapabilities::none();
    }
    domain::errors::Result<void> load(const domain::media::MediaLocator&,
                                      const playback::LoadOptions&) override {
        return notReady();
    }
    domain::errors::Result<void> play() override {
        return notReady();
    }
    domain::errors::Result<void> pause() override {
        return notReady();
    }
    domain::errors::Result<void> stop() override {
        if (shutDown_) {
            return notReady();
        }
        return domain::errors::Result<void>::ok();
    }
    domain::errors::Result<void> seek(const playback::SeekRequest&) override {
        return notReady();
    }
    domain::errors::Result<void> setVolume(double) override {
        return notReady();
    }
    domain::errors::Result<void> setMute(bool) override {
        return notReady();
    }
    domain::errors::Result<void> setSpeed(double) override {
        return notReady();
    }
    domain::errors::Result<void> selectTrack(domain::playback::TrackKind,
                                             std::optional<std::int64_t>) override {
        return notReady();
    }
    domain::errors::Result<void> addExternalSubtitle(const domain::media::MediaLocator&) override {
        return notReady();
    }
    domain::errors::Result<void> setAudioDelay(std::chrono::milliseconds) override {
        return notReady();
    }
    domain::errors::Result<void> setSubtitleDelay(std::chrono::milliseconds) override {
        return notReady();
    }
    domain::errors::Result<playback::PropertyValue> getProperty(std::string_view) const override {
        return domain::errors::Result<playback::PropertyValue>::err(notReady().error());
    }
    domain::errors::Result<void> setProperty(std::string_view,
                                             const playback::PropertyValue&) override {
        return notReady();
    }
    playback::SubscriptionId subscribe(playback::IEngineEventListener*) override {
        return 0;
    }
    void unsubscribe(playback::SubscriptionId) override {}
    void shutdown() noexcept override {
        shutDown_ = true;
    }

  private:
    domain::errors::Result<void> notReady() const {
        return domain::errors::Result<void>::err(
            domain::errors::makeError(shutDown_ ? domain::errors::ErrorCode::InternalInvalidState
                                                : domain::errors::ErrorCode::InternalNotImplemented,
                                      "error.engine.placeholder"));
    }

    bool shutDown_{false};
};

} // namespace

AppComposition::AppComposition(Dependencies deps)
    : logger_(std::move(deps.logger)), fileSystem_(std::move(deps.fileSystem)),
      clock_(std::move(deps.clock)), platformInfo_(std::move(deps.platformInfo)),
      dispatcher_(std::move(deps.dispatcher)), settingsStore_(std::move(deps.settingsStore)),
      engine_(std::move(deps.engine)) {}

AppComposition::~AppComposition() {
    shutdown();
}

std::unique_ptr<AppComposition> AppComposition::createDefault(std::string configDirOverride) {
    Dependencies deps;
    deps.logger = std::make_unique<domain::logging::ConsoleLogger>();
    deps.fileSystem = std::make_unique<storage::StdFileSystem>();
    deps.clock = std::make_unique<SystemClock>();
    deps.platformInfo = std::make_unique<HostPlatformInfo>();
    deps.dispatcher = std::make_unique<concurrency::ManualDispatcher>();

    const std::string cfgDir = configDirOverride.empty()
                                   ? storage::resolveSettingsConfigDirectory(*deps.platformInfo)
                                   : std::move(configDirOverride);

    deps.settingsStore = std::make_unique<storage::JsonSettingsStore>(cfgDir, *deps.fileSystem,
                                                                      *deps.clock, *deps.logger);
    deps.engine = std::make_unique<PlaceholderEngine>();

    return std::make_unique<AppComposition>(std::move(deps));
}

void AppComposition::shutdown() noexcept {
    if (shutDown_) {
        return;
    }
    shutDown_ = true;

    // 1. Stop playback & shut down engine first
    if (engine_) {
        (void)engine_->stop();
        engine_->shutdown();
    }

    // 2. Release engine before stores and logger
    engine_.reset();

    // 3. Release settings store and supporting services
    settingsStore_.reset();
    dispatcher_.reset();
    platformInfo_.reset();
    clock_.reset();
    fileSystem_.reset();

    // 4. Release logger last
    logger_.reset();
}

} // namespace aurora::app::composition
