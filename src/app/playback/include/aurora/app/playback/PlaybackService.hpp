#pragma once

#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/concurrency/IDispatcher.hpp"
#include "aurora/app/storage/IFileSystem.hpp"
#include "aurora/domain/logging/ILogger.hpp"
#include "aurora/domain/playback/PlaybackError.hpp"
#include "aurora/domain/playback/PlaybackStateMachine.hpp"
#include "aurora/playback/IPlaybackEngine.hpp"

#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace aurora::app::playback {

class IPlaybackServiceObserver {
public:
    virtual ~IPlaybackServiceObserver() = default;
    virtual void onPlaybackStateChanged(domain::playback::PlaybackState state) = 0;
    virtual void onPlaybackPositionChanged(const domain::playback::PlaybackPosition& pos) = 0;
    virtual void onPlaybackError(const domain::errors::Error& err) = 0;
};

/// Application-layer playback service driving PlaybackStateMachine and IPlaybackEngine.
/// Guards against rapid-reopen races via a monotonic loadGenerationId.
class PlaybackService final : public IPlaybackService,
                              public aurora::playback::IEngineEventListener {
public:
    PlaybackService(
        aurora::playback::IPlaybackEngine& engine,
        concurrency::IDispatcher& uiDispatcher,
        storage::IFileSystem& fileSystem,
        domain::logging::ILogger& logger
    );
    ~PlaybackService() override;

    PlaybackService(const PlaybackService&) = delete;
    PlaybackService& operator=(const PlaybackService&) = delete;

    void addObserver(IPlaybackServiceObserver* observer);
    void removeObserver(IPlaybackServiceObserver* observer);

    void open(const PlaybackOpenRequest& request, CompletionCallback onDone) override;
    void play(CompletionCallback onDone) override;
    void pause(CompletionCallback onDone) override;
    void togglePlayPause(CompletionCallback onDone);
    void stop(CompletionCallback onDone) override;
    void seek(const PlaybackSeekTarget& target, CompletionCallback onDone) override;

    domain::errors::Result<void> setVolume(double volume01) override;
    domain::errors::Result<void> setMute(bool muted) override;
    domain::errors::Result<void> setSpeed(double speed) override;

    domain::errors::Result<void> selectTrack(
        domain::playback::TrackKind kind,
        std::optional<std::int64_t> trackId
    ) override;
    void addExternalSubtitle(
        const domain::media::MediaLocator& subtitleLocator,
        CompletionCallback onDone
    ) override;

    domain::errors::Result<std::uint64_t> enqueue(domain::media::MediaItem item) override;
    domain::errors::Result<void> removeFromQueue(std::size_t index) override;
    void next(CompletionCallback onDone) override;
    void previous(CompletionCallback onDone) override;

    [[nodiscard]] domain::playback::PlaybackState state() const noexcept override;
    [[nodiscard]] domain::playback::PlaybackPosition position() const noexcept override;
    [[nodiscard]] domain::playback::PlaybackCapabilities capabilities() const noexcept override;
    [[nodiscard]] std::vector<domain::playback::TrackInfo> tracks() const override;

    [[nodiscard]] std::uint64_t currentLoadGeneration() const noexcept;
    [[nodiscard]] bool reentrantDeliveryDetected() const noexcept;

    void onEngineEvent(const aurora::playback::EngineEvent& event) override;
    void onEngineEventForGeneration(
        std::uint64_t generationId,
        const aurora::playback::EngineEvent& event
    );

private:
    void handleEventLocked(
        const aurora::playback::EngineEvent& event,
        std::optional<aurora::playback::SeekRequest>& seekToDispatch
    );
    [[nodiscard]] aurora::playback::SeekRequest buildClampedSeekLocked(
        const PlaybackSeekTarget& target
    ) const noexcept;
    void notifyState(domain::playback::PlaybackState st);
    void notifyPosition(const domain::playback::PlaybackPosition& pos);
    void notifyError(const domain::errors::Error& err);

    aurora::playback::IPlaybackEngine& engine_;
    concurrency::IDispatcher& uiDispatcher_;
    storage::IFileSystem& fileSystem_;
    domain::logging::ILogger& logger_;
    aurora::playback::SubscriptionId subId_{0};

    mutable std::mutex mutex_{};
    bool inEngineCall_{false};
    std::thread::id engineCallThread_{};
    bool reentrantDeliveryDetected_{false};
    domain::playback::PlaybackState state_{domain::playback::PlaybackState::Idle};
    domain::playback::PlaybackPosition position_{};
    std::vector<domain::playback::TrackInfo> tracks_{};
    std::uint64_t loadGeneration_{0};
    std::optional<PlaybackSeekTarget> pendingSeek_{};
    std::vector<IPlaybackServiceObserver*> observers_{};
};

} // namespace aurora::app::playback
