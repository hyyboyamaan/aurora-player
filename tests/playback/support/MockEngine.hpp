#pragma once

#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include <memory>

#include "TestClock.hpp"
#include "aurora/playback/IPlaybackEngine.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace aurora::tests::playback {

/// Deterministic, scriptable IPlaybackEngine implementation for contract and
/// fault-injection tests. Uses FakeClock with zero real-time sleeps.
class MockEngine final : public aurora::playback::IPlaybackEngine {
public:
    explicit MockEngine(
        FakeClock* clock = nullptr,
        aurora::app::concurrency::IDispatcher* dispatcher = nullptr
    );
    ~MockEngine() override;
    void pumpEvents();

    [[nodiscard]] aurora::domain::playback::PlaybackCapabilities capabilities()
        const noexcept override;
    void setCapabilities(aurora::domain::playback::PlaybackCapabilities caps) noexcept;

    aurora::domain::errors::Result<void> load(
        const aurora::domain::media::MediaLocator& locator,
        const aurora::playback::LoadOptions& options = {}
    ) override;

    aurora::domain::errors::Result<void> play() override;
    aurora::domain::errors::Result<void> pause() override;
    aurora::domain::errors::Result<void> stop() override;
    aurora::domain::errors::Result<void> seek(const aurora::playback::SeekRequest& request) override;

    aurora::domain::errors::Result<void> setVolume(double volume01) override;
    aurora::domain::errors::Result<void> setMute(bool muted) override;
    aurora::domain::errors::Result<void> setSpeed(double speed) override;

    aurora::domain::errors::Result<void> selectTrack(
        aurora::domain::playback::TrackKind kind,
        std::optional<std::int64_t> trackId
    ) override;
    aurora::domain::errors::Result<void> addExternalSubtitle(
        const aurora::domain::media::MediaLocator& subtitleLocator
    ) override;

    aurora::domain::errors::Result<void> setAudioDelay(std::chrono::milliseconds delay) override;
    aurora::domain::errors::Result<void> setSubtitleDelay(std::chrono::milliseconds delay) override;

    [[nodiscard]] aurora::domain::errors::Result<aurora::playback::PropertyValue> getProperty(
        std::string_view name
    ) const override;
    aurora::domain::errors::Result<void> setProperty(
        std::string_view name,
        const aurora::playback::PropertyValue& value
    ) override;

    aurora::playback::SubscriptionId subscribe(
        aurora::playback::IEngineEventListener* listener
    ) override;
    void unsubscribe(aurora::playback::SubscriptionId id) override;

    void shutdown() noexcept override;

    // --- Scriptable timeline & fault-injection hooks ---
    void setScriptedDuration(std::optional<std::chrono::milliseconds> duration) noexcept;
    void setScriptedTracks(std::vector<aurora::domain::playback::TrackInfo> tracks);
    void completeLoad();
    void advancePlayback(std::chrono::milliseconds elapsed);
    void emitBuffering(bool buffering, std::optional<double> percentage = std::nullopt);
    void emitEndOfFile(aurora::playback::EndOfFileReason reason = aurora::playback::EndOfFileReason::Natural);

    void injectLoadFailure(aurora::domain::errors::Error err);
    void injectMidPlayError(aurora::domain::errors::Error err);
    void injectEventFlood(std::size_t count);
    void injectOutOfOrderPositionEvent(std::chrono::milliseconds outOfOrderPos);
    void setSimulatedShutdownDuration(std::chrono::milliseconds duration) noexcept;

    [[nodiscard]] aurora::domain::playback::PlaybackState state() const noexcept;
    [[nodiscard]] bool isShutDown() const noexcept;
    [[nodiscard]] std::size_t setVolumeCount() const noexcept;
    [[nodiscard]] std::size_t setMuteCount() const noexcept;
    [[nodiscard]] std::size_t setSpeedCount() const noexcept;
    [[nodiscard]] std::size_t setAudioDelayCount() const noexcept;
    [[nodiscard]] std::size_t setSubDelayCount() const noexcept;
    [[nodiscard]] std::chrono::milliseconds currentAudioDelay() const noexcept;
    [[nodiscard]] std::chrono::milliseconds currentSubtitleDelay() const noexcept;
    void simulateRecreationReset() noexcept;
    [[nodiscard]] std::size_t addExternalSubtitleCount() const noexcept;
    [[nodiscard]] std::string lastExternalSubtitlePath() const;
    void injectAddExternalSubtitleFailure(aurora::domain::errors::Error err);
    [[nodiscard]] double currentVolume() const noexcept;
    [[nodiscard]] bool currentMuted() const noexcept;
    [[nodiscard]] double currentSpeed() const noexcept;

private:
    aurora::domain::errors::Result<void> postShutdownError() const;
    void transitionTo(aurora::domain::playback::PlaybackState next);
    void emit(const aurora::playback::EngineEvent& event);

    FakeClock ownedClock_{};
    FakeClock* clock_;
    mutable std::mutex mutex_{};
    aurora::app::concurrency::ManualDispatcher ownedDispatcher_{};
    aurora::app::concurrency::IDispatcher* dispatcher_{nullptr};

    aurora::domain::playback::PlaybackCapabilities capabilities_{
        aurora::domain::playback::PlaybackCapabilities::allMvpDesktop()
    };
    aurora::domain::playback::PlaybackState state_{aurora::domain::playback::PlaybackState::Idle};
    bool shutDown_{false};
    bool startPausedPending_{false};

    std::optional<aurora::domain::media::MediaLocator> currentLocator_{};
    std::chrono::milliseconds position_{0};
    std::optional<std::chrono::milliseconds> scriptedDuration_{std::chrono::milliseconds{120000}};
    std::vector<aurora::domain::playback::TrackInfo> tracks_{};

    double volume_{1.0};
    bool muted_{false};
    double speed_{1.0};
    std::size_t setVolumeCount_{0};
    std::size_t setMuteCount_{0};
    std::size_t setSpeedCount_{0};
    std::size_t setAudioDelayCount_{0};
    std::size_t setSubDelayCount_{0};
    std::size_t addExternalSubtitleCount_{0};
    std::string lastExternalSubtitlePath_{};
    std::optional<aurora::domain::errors::Error> pendingAddSubtitleFailure_{};
    std::chrono::milliseconds audioDelay_{0};
    std::chrono::milliseconds subtitleDelay_{0};
    std::map<std::string, aurora::playback::PropertyValue, std::less<>> properties_{};

    std::optional<aurora::domain::errors::Error> pendingLoadFailure_{};
    std::chrono::milliseconds simulatedShutdownDuration_{0};

    struct ListenerState {
        std::mutex mutex{};
        bool alive{true};
        std::vector<std::pair<aurora::playback::SubscriptionId, aurora::playback::IEngineEventListener*>>
            listeners{};
    };

    aurora::playback::SubscriptionId nextSubId_{1};
    std::shared_ptr<ListenerState> listenerState_{std::make_shared<ListenerState>()};
};

} // namespace aurora::tests::playback
