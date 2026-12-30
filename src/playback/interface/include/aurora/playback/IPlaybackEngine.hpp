#pragma once

#include "aurora/domain/errors/Error.hpp"
#include "aurora/domain/errors/Result.hpp"
#include "aurora/domain/media/MediaLocator.hpp"
#include "aurora/domain/playback/PlaybackCapabilities.hpp"
#include "aurora/domain/playback/TrackInfo.hpp"
#include "aurora/playback/EngineEvents.hpp"
#include "aurora/playback/EngineTypes.hpp"
#include "aurora/playback/IVideoRenderer.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

namespace aurora::playback {

/// Pure C++20 playback engine contract with zero backend-specific types.
///
/// Threading & Lifetime Contract:
/// 1. Command calls: Safe to invoke from the Application control thread; implementations
///    must serialize or synchronize internal engine access.
/// 2. Event delivery: `IEngineEventListener::onEngineEvent` may be invoked on an
///    internal engine/adapter thread. Listeners must marshal to the UI thread if needed
///    and must NOT call `shutdown()` synchronously from inside `onEngineEvent`.
/// 3. Synchronous Result<> model: All command methods return `Result<>` synchronously
///    (reporting immediate validation, capability, or state errors), while asynchronous
///    media progress and state transitions arrive via `EngineEvent`.
/// 4. Post-shutdown behavior: `shutdown()` is idempotent. Calling any command method
///    after `shutdown()` must return `Result::err(ErrorCode::InternalInvalidState)`
///    and must never cause undefined behavior.
class IPlaybackEngine {
  public:
    virtual ~IPlaybackEngine() = default;

    [[nodiscard]] virtual domain::playback::PlaybackCapabilities capabilities() const noexcept = 0;

    virtual domain::errors::Result<void> load(const domain::media::MediaLocator& locator,
                                              const LoadOptions& options = {}) = 0;

    virtual domain::errors::Result<void> play() = 0;
    virtual domain::errors::Result<void> pause() = 0;
    virtual domain::errors::Result<void> stop() = 0;
    virtual domain::errors::Result<void> seek(const SeekRequest& request) = 0;

    virtual domain::errors::Result<void> setVolume(double volume01) = 0;
    virtual domain::errors::Result<void> setMute(bool muted) = 0;
    virtual domain::errors::Result<void> setSpeed(double speed) = 0;

    virtual domain::errors::Result<void> selectTrack(domain::playback::TrackKind kind,
                                                     std::optional<std::int64_t> trackId) = 0;
    virtual domain::errors::Result<void>
    addExternalSubtitle(const domain::media::MediaLocator& subtitleLocator) = 0;

    virtual domain::errors::Result<void> setAudioDelay(std::chrono::milliseconds delay) = 0;
    virtual domain::errors::Result<void> setSubtitleDelay(std::chrono::milliseconds delay) = 0;

    virtual domain::errors::Result<void> frameStepForward() {
        return domain::errors::Result<void>::err(domain::errors::makeError(
            domain::errors::ErrorCode::InternalInvalidState, "error.playback.unsupported",
            "Frame step forward unsupported", false));
    }
    virtual domain::errors::Result<void> frameStepBackward() {
        return domain::errors::Result<void>::err(domain::errors::makeError(
            domain::errors::ErrorCode::InternalInvalidState, "error.playback.unsupported",
            "Frame step backward unsupported", false));
    }

    [[nodiscard]] virtual domain::errors::Result<PropertyValue>
    getProperty(std::string_view name) const = 0;
    virtual domain::errors::Result<void> setProperty(std::string_view name,
                                                     const PropertyValue& value) = 0;

    virtual SubscriptionId subscribe(IEngineEventListener* listener) = 0;
    virtual void unsubscribe(SubscriptionId id) = 0;

    virtual void shutdown() noexcept = 0;

    [[nodiscard]] virtual IVideoRenderer* videoRenderer() noexcept {
        return nullptr;
    }
};

} // namespace aurora::playback
