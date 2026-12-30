#pragma once

#include "aurora/playback/IPlaybackEngine.hpp"

#include <chrono>
#include <functional>
#include <memory>
#include <string>

namespace aurora::playback::mpv {

struct MpvEngineConfig {
    std::string vo{"null"};
    std::string ao{"null"};
    bool allowNetwork{false};
    std::function<void(std::function<void()>)> dispatchFn{};
};

/// libmpv-backed IPlaybackEngine implementation.
/// Uses PIMPL so <mpv/client.h> never leaks to callers including this header.
class MpvEngine final : public IPlaybackEngine {
  public:
    explicit MpvEngine(MpvEngineConfig config = {});
    ~MpvEngine() override;

    MpvEngine(const MpvEngine&) = delete;
    MpvEngine& operator=(const MpvEngine&) = delete;
    MpvEngine(MpvEngine&&) = delete;
    MpvEngine& operator=(MpvEngine&&) = delete;

    [[nodiscard]] domain::playback::PlaybackCapabilities capabilities() const noexcept override;

    domain::errors::Result<void> load(const domain::media::MediaLocator& locator,
                                      const LoadOptions& options = {}) override;

    domain::errors::Result<void> play() override;
    domain::errors::Result<void> pause() override;
    domain::errors::Result<void> stop() override;
    domain::errors::Result<void> seek(const SeekRequest& request) override;

    domain::errors::Result<void> setVolume(double volume01) override;
    domain::errors::Result<void> setMute(bool muted) override;
    domain::errors::Result<void> setSpeed(double speed) override;

    domain::errors::Result<void> selectTrack(domain::playback::TrackKind kind,
                                             std::optional<std::int64_t> trackId) override;
    domain::errors::Result<void>
    addExternalSubtitle(const domain::media::MediaLocator& subtitleLocator) override;

    domain::errors::Result<void> setAudioDelay(std::chrono::milliseconds delay) override;
    domain::errors::Result<void> setSubtitleDelay(std::chrono::milliseconds delay) override;
    domain::errors::Result<void> frameStepForward() override;
    domain::errors::Result<void> frameStepBackward() override;

    [[nodiscard]] domain::errors::Result<PropertyValue>
    getProperty(std::string_view name) const override;
    domain::errors::Result<void> setProperty(std::string_view name,
                                             const PropertyValue& value) override;

    SubscriptionId subscribe(IEngineEventListener* listener) override;
    void unsubscribe(SubscriptionId id) override;

    void shutdown() noexcept override;
    [[nodiscard]] IVideoRenderer* videoRenderer() noexcept override;

    void pumpEvents();
    [[nodiscard]] bool waitForState(domain::playback::PlaybackState target,
                                    std::chrono::milliseconds timeout = std::chrono::milliseconds{
                                        5000});
    [[nodiscard]] domain::playback::PlaybackState state() const noexcept;
    [[nodiscard]] bool isInitialized() const noexcept;
    [[nodiscard]] std::optional<domain::errors::Error> initError() const noexcept;
    [[nodiscard]] std::string lastRawMpvError() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace aurora::playback::mpv
