#pragma once

#include "aurora/app/ISettingsStore.hpp"
#include "aurora/app/ISystemServices.hpp"
#include "aurora/app/concurrency/IDispatcher.hpp"
#include "aurora/app/storage/IFileSystem.hpp"
#include "aurora/domain/logging/ILogger.hpp"
#include "aurora/playback/IPlaybackEngine.hpp"

#include <memory>
#include <string>

namespace aurora::app::composition {

/// Composition root using pure constructor injection (zero global mutable state,
/// zero service-locator singletons).
///
/// Destruction / Shutdown Order (explicit):
///   1. Stop playback and call engine->shutdown()
///   2. Release playback engine
///   3. Release settings store (after any final persistence)
///   4. Release dispatcher, platform info, filesystem, clock
///   5. Release logger last
class AppComposition {
  public:
    struct Dependencies {
        std::unique_ptr<domain::logging::ILogger> logger;
        std::unique_ptr<storage::IFileSystem> fileSystem;
        std::unique_ptr<IClock> clock;
        std::unique_ptr<IPlatformInfo> platformInfo;
        std::unique_ptr<concurrency::IDispatcher> dispatcher;
        std::unique_ptr<ISettingsStore> settingsStore;
        std::unique_ptr<playback::IPlaybackEngine> engine;
    };

    explicit AppComposition(Dependencies deps);
    ~AppComposition();

    AppComposition(const AppComposition&) = delete;
    AppComposition& operator=(const AppComposition&) = delete;
    AppComposition(AppComposition&&) = delete;
    AppComposition& operator=(AppComposition&&) = delete;

    /// Builds the default production wiring (uses placeholder engine until Slice 031).
    [[nodiscard]] static std::unique_ptr<AppComposition>
    createDefault(std::string configDirOverride = {});

    /// Performs deterministic teardown: stop playback -> persist -> release engine.
    /// Idempotent.
    void shutdown() noexcept;

    [[nodiscard]] bool isShutDown() const noexcept {
        return shutDown_;
    }

    [[nodiscard]] domain::logging::ILogger& logger() noexcept {
        return *logger_;
    }
    [[nodiscard]] storage::IFileSystem& fileSystem() noexcept {
        return *fileSystem_;
    }
    [[nodiscard]] IClock& clock() noexcept {
        return *clock_;
    }
    [[nodiscard]] IPlatformInfo& platformInfo() noexcept {
        return *platformInfo_;
    }
    [[nodiscard]] concurrency::IDispatcher& dispatcher() noexcept {
        return *dispatcher_;
    }
    [[nodiscard]] ISettingsStore& settingsStore() noexcept {
        return *settingsStore_;
    }
    [[nodiscard]] playback::IPlaybackEngine& engine() noexcept {
        return *engine_;
    }

  private:
    // Declared in reverse-destruction order (logger destroyed last).
    std::unique_ptr<domain::logging::ILogger> logger_;
    std::unique_ptr<storage::IFileSystem> fileSystem_;
    std::unique_ptr<IClock> clock_;
    std::unique_ptr<IPlatformInfo> platformInfo_;
    std::unique_ptr<concurrency::IDispatcher> dispatcher_;
    std::unique_ptr<ISettingsStore> settingsStore_;
    std::unique_ptr<playback::IPlaybackEngine> engine_;
    bool shutDown_{false};
};

} // namespace aurora::app::composition
