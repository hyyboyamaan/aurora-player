#pragma once

#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/ISettingsStore.hpp"
#include "aurora/app/ISystemServices.hpp"
#include "aurora/app/concurrency/IDispatcher.hpp"
#include "aurora/app/playback/SubtitleLoader.hpp"
#include "aurora/app/storage/IFileSystem.hpp"
#include "aurora/domain/logging/ILogger.hpp"
#include "aurora/domain/playback/PlaybackError.hpp"
#include "aurora/domain/playback/PlaybackStateMachine.hpp"
#include "aurora/domain/queue/PlaybackQueue.hpp"
#include "aurora/playback/IPlaybackEngine.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

namespace aurora::app::playback {

class IPlaybackServiceObserver {
  public:
    virtual ~IPlaybackServiceObserver() = default;
    virtual void onPlaybackStateChanged(domain::playback::PlaybackState state) = 0;
    virtual void onPlaybackPositionChanged(const domain::playback::PlaybackPosition& pos) = 0;
    virtual void onPlaybackError(const domain::errors::Error& err) = 0;
    virtual void onPlaybackVolumeChanged(double /*volume01*/) {}
    virtual void onPlaybackMuteChanged(bool /*muted*/) {}
    virtual void onPlaybackSpeedChanged(double /*speed*/) {}
    virtual void onPlaybackPitchCorrectionChanged(bool /*enabled*/) {}
    virtual void
    onPlaybackTracksChanged(const std::vector<domain::playback::TrackInfo>& /*tracks*/) {}
    virtual void
    onPlaybackChaptersChanged(const std::vector<domain::playback::ChapterInfo>& /*chapters*/) {}
    virtual void onPlaybackSelectedTracksChanged(std::optional<std::int64_t> /*audioTrackId*/,
                                                 std::optional<std::int64_t> /*subtitleTrackId*/,
                                                 std::optional<std::int64_t> /*videoTrackId*/
    ) {}
    virtual void onPlaybackAudioDelayChanged(std::int64_t /*delayMs*/) {}
    virtual void onPlaybackSubDelayChanged(std::int64_t /*delayMs*/) {}
};

/// Application-layer playback service driving PlaybackStateMachine and IPlaybackEngine.
/// Guards against rapid-reopen races via a monotonic loadGenerationId.
///
/// Mute & Volume-While-Muted Rule Table:
/// | State          | Action         | muted_ | Stored volume_ | Engine behavior |
/// |----------------|----------------|--------|----------------|----------------------------------------|
/// | Unmuted (V)    | setMute(true)  | true   | V (preserved)  | mute=true (prior volume V
/// preserved)   | | Muted (V)      | setMute(false) | false  | V (restored)   | setVolume(V) +
/// mute=false              | | Muted (V)      | setVolume(V2)  | true   | V2             |
/// setVolume(V2) without unmuting         | | Unmuted (V)    | setVolume(V2)  | false  | V2 |
/// setVolume(V2)                          |
class PlaybackService final : public IPlaybackService,
                              public aurora::playback::IEngineEventListener {
  public:
    static constexpr double kMinVolume01 = 0.0;
    static constexpr double kMaxStandardVolume01 = 1.0;
    static constexpr double kMaxSoftBoostVolume01 = 1.5;
    static constexpr double kMinSpeed = 0.25;
    static constexpr double kMaxSpeed = 4.0;
    static constexpr std::chrono::milliseconds kMinDelay{-60000};
    static constexpr std::chrono::milliseconds kMaxDelay{60000};
    static constexpr std::chrono::milliseconds kDelayStepSmall{50};
    static constexpr std::chrono::milliseconds kDelayStepLarge{100};
    static constexpr std::array<double, 9> kSpeedPresets{0.25, 0.5, 0.75, 1.0, 1.25,
                                                         1.5,  2.0, 3.0,  4.0};

    PlaybackService(aurora::playback::IPlaybackEngine& engine,
                    concurrency::IDispatcher& uiDispatcher, storage::IFileSystem& fileSystem,
                    domain::logging::ILogger& logger, ISettingsStore* settingsStore = nullptr,
                    const IClock* clock = nullptr, std::int64_t settingsThrottleMs = 250);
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
    domain::errors::Result<void> setVolumePercent(double percent);
    domain::errors::Result<void> setMute(bool muted) override;
    domain::errors::Result<void> setSpeed(double speed) override;
    domain::errors::Result<void> stepSpeed(int delta);
    domain::errors::Result<void> setSoftBoostEnabled(bool enabled);
    domain::errors::Result<void> setPitchCorrectionEnabled(bool enabled);
    domain::errors::Result<void> setSubDelay(std::chrono::milliseconds delay);
    domain::errors::Result<void> setSubDelaySeconds(double seconds);
    domain::errors::Result<void> adjustSubDelay(std::chrono::milliseconds delta) override;
    domain::errors::Result<void> setSubtitleMarginY(std::int64_t marginPx) override;
    domain::errors::Result<void> setDisplayRefreshRateHz(double hz) override;
    domain::errors::Result<void> resetSubDelay();
    domain::errors::Result<void> setAudioDelay(std::chrono::milliseconds delay);
    domain::errors::Result<void> setAudioDelaySeconds(double seconds);
    domain::errors::Result<void> adjustAudioDelay(std::chrono::milliseconds delta);
    domain::errors::Result<void> resetAudioDelay();
    void reapplyDelaysAfterEngineRecreation();
    void flushSettings();

    /// Default-Selection Precedence Table (applied on load when no prior valid selection exists):
    /// | Tier | Audio                              | Subtitle                              |
    /// |------|------------------------------------|---------------------------------------|
    /// |  1   | User preferred language (if set)   | User preferred language (if set)      |
    /// |  2   | (N/A)                              | Forced subtitle flag (isForced)       |
    /// |  3   | Container default (isDefault)      | Container default (isDefault)         |
    /// |  4   | First available audio track        | Off (std::nullopt)                    |
    domain::errors::Result<void> selectTrack(domain::playback::TrackKind kind,
                                             std::optional<std::int64_t> trackId) override;
    void setPreferredAudioLanguage(std::string language);
    void setPreferredSubtitleLanguage(std::string language);
    void setRecordHistoryEnabled(bool enabled);
    void setSubtitleFallbackCodepage(std::string codepage);
    void setSubtitleAutoDiscoveryEnabled(bool enabled);
    void addExternalSubtitle(const domain::media::MediaLocator& subtitleLocator, bool selectNow,
                             CompletionCallback onDone) override;
    domain::errors::Result<void> removeExternalSubtitle(std::int64_t trackId) override;

    domain::errors::Result<std::uint64_t> enqueue(domain::media::MediaItem item) override;
    domain::errors::Result<void> removeFromQueue(std::size_t index) override;
    domain::errors::Result<void> moveQueueItem(std::size_t fromIndex, std::size_t toIndex);
    void clearQueue();
    void playQueueIndex(std::size_t index, CompletionCallback onDone);
    void openCurrentQueueItem(CompletionCallback onDone);
    void setRepeatMode(domain::queue::RepeatMode mode);
    [[nodiscard]] domain::queue::RepeatMode repeatMode() const noexcept;
    void next(CompletionCallback onDone) override;
    void previous(CompletionCallback onDone) override;

    [[nodiscard]] domain::playback::PlaybackState state() const noexcept override;
    [[nodiscard]] domain::playback::PlaybackPosition position() const noexcept override;
    [[nodiscard]] domain::playback::PlaybackCapabilities capabilities() const noexcept override;
    [[nodiscard]] std::vector<domain::playback::TrackInfo> tracks() const override;
    [[nodiscard]] std::vector<domain::playback::ChapterInfo> chapters() const override;
    domain::errors::Result<void> jumpToChapter(std::size_t index) override;
    domain::errors::Result<void> nextChapter() override;
    domain::errors::Result<void> previousChapter() override;
    domain::errors::Result<void> frameStepForward() override;
    domain::errors::Result<void> frameStepBackward() override;
    domain::errors::Result<void> setAbLoopA() override;
    domain::errors::Result<void> setAbLoopB() override;
    domain::errors::Result<void> cycleAbLoop() override;
    void clearAbLoop() override;
    [[nodiscard]] domain::playback::AbLoopState abLoopState() const override;

    [[nodiscard]] std::uint64_t currentLoadGeneration() const noexcept;
    [[nodiscard]] bool reentrantDeliveryDetected() const noexcept;
    [[nodiscard]] double volume() const noexcept;
    [[nodiscard]] double volumePercent() const noexcept;
    [[nodiscard]] bool isMuted() const noexcept;
    [[nodiscard]] double speed() const noexcept;
    [[nodiscard]] bool softBoostEnabled() const noexcept;
    [[nodiscard]] bool clippingWarning() const noexcept;
    [[nodiscard]] bool isPitchCorrectionSupported() const noexcept;
    [[nodiscard]] bool pitchCorrectionEnabled() const noexcept;
    [[nodiscard]] std::optional<std::int64_t>
    selectedTrackId(domain::playback::TrackKind kind) const noexcept;
    [[nodiscard]] std::string preferredAudioLanguage() const;
    [[nodiscard]] std::string preferredSubtitleLanguage() const;
    [[nodiscard]] bool recordHistoryEnabled() const noexcept;
    [[nodiscard]] std::string subtitleFallbackCodepage() const;
    [[nodiscard]] bool subtitleAutoDiscoveryEnabled() const noexcept;
    [[nodiscard]] std::string lastSubtitleWarningKey() const;
    [[nodiscard]] std::chrono::milliseconds audioDelay() const noexcept;
    [[nodiscard]] std::chrono::milliseconds subDelay() const noexcept;
    [[nodiscard]] bool isGaplessSupported() const noexcept;
    [[nodiscard]] domain::queue::PlaybackQueue& queue() noexcept;
    [[nodiscard]] const domain::queue::PlaybackQueue& queue() const noexcept;

    void onEngineEvent(const aurora::playback::EngineEvent& event) override;
    void onEngineEventForGeneration(std::uint64_t generationId,
                                    const aurora::playback::EngineEvent& event);

  private:
    struct PendingTrackSelection {
        domain::playback::TrackKind kind;
        std::optional<std::int64_t> trackId;
    };

    struct PendingQueueAction {
        bool restartInPlace{false};
        std::optional<domain::media::MediaLocator> openLocator{};
    };

    void openInternal(const PlaybackOpenRequest& request, bool fromQueue,
                      CompletionCallback onDone);
    void handleQueueOpenFailure(CompletionCallback onDone);

    void handleEventLocked(const aurora::playback::EngineEvent& event,
                           std::optional<aurora::playback::SeekRequest>& seekToDispatch,
                           std::vector<PendingTrackSelection>& trackSelectionsToDispatch,
                           bool& reapplyDelays, PendingQueueAction& queueAction);
    [[nodiscard]] std::optional<std::int64_t>
    resolveDefaultTrackLocked(domain::playback::TrackKind kind) const;
    void syncSelectedFlagsLocked();
    void persistTrackPreferenceIfAllowed(const std::string& itemKey,
                                         domain::playback::TrackKind kind,
                                         std::optional<std::int64_t> trackId);
    [[nodiscard]] std::optional<std::int64_t>
    loadPersistedTrackPreference(const std::string& itemKey,
                                 domain::playback::TrackKind kind) const;
    [[nodiscard]] aurora::playback::SeekRequest
    buildClampedSeekLocked(const PlaybackSeekTarget& target) const noexcept;
    void notifyState(domain::playback::PlaybackState st);
    void notifyPosition(const domain::playback::PlaybackPosition& pos);
    void notifyError(const domain::errors::Error& err);
    void notifyVolume(double volume01);
    void notifyMute(bool muted);
    void notifySpeed(double speed);
    void notifyPitchCorrection(bool enabled);
    void notifyTracks(const std::vector<domain::playback::TrackInfo>& tracks);
    void notifyChapters(const std::vector<domain::playback::ChapterInfo>& chapters);
    void notifySelectedTracks();
    void notifyAudioDelay(std::int64_t delayMs);
    void notifySubDelay(std::int64_t delayMs);
    void persistDelayPreferenceIfAllowed(const std::string& itemKey, bool isAudio,
                                         std::chrono::milliseconds delay);
    [[nodiscard]] std::optional<std::chrono::milliseconds>
    loadPersistedDelayPreference(const std::string& itemKey, bool isAudio) const;
    void loadPersistedAudioSettings();
    void persistAudioSettingsIfDue(bool force);
    void syncAbLoopToEngine(const domain::playback::AbLoopState& state);

    aurora::playback::IPlaybackEngine& engine_;
    concurrency::IDispatcher& uiDispatcher_;
    storage::IFileSystem& fileSystem_;
    domain::logging::ILogger& logger_;
    ISettingsStore* settingsStore_{nullptr};
    const IClock* clock_{nullptr};
    std::int64_t settingsThrottleMs_{250};
    aurora::playback::SubscriptionId subId_{0};

    mutable std::mutex mutex_{};
    bool inEngineCall_{false};
    std::thread::id engineCallThread_{};
    bool reentrantDeliveryDetected_{false};
    domain::playback::PlaybackState state_{domain::playback::PlaybackState::Idle};
    domain::playback::PlaybackPosition position_{};
    std::vector<domain::playback::TrackInfo> tracks_{};
    std::vector<domain::playback::ChapterInfo> chapters_{};
    domain::playback::AbLoopModel abLoop_{};
    std::uint64_t loadGeneration_{0};
    std::optional<PlaybackSeekTarget> pendingSeek_{};
    double volume_{1.0};
    bool muted_{false};
    double speed_{1.0};
    bool softBoostEnabled_{false};
    bool pitchCorrectionEnabled_{true};
    bool settingsDirty_{false};
    std::int64_t lastSettingsSaveMs_{-1000000};
    std::string preferredAudioLanguage_{};
    std::string preferredSubtitleLanguage_{};
    bool recordHistoryEnabled_{false};
    std::string subtitleFallbackCodepage_{};
    bool subtitleAutoDiscoveryEnabled_{false};
    std::string lastSubtitleWarningKey_{};
    std::string currentItemKey_{};
    std::string lastLoadedItemKey_{};
    bool pendingDefaultTrackPolicy_{false};
    bool pendingDelayReapply_{false};
    std::chrono::milliseconds audioDelay_{0};
    std::chrono::milliseconds subDelay_{0};
    std::uint64_t trackListGeneration_{0};
    std::optional<std::int64_t> selectedAudioTrackId_{};
    std::optional<std::int64_t> selectedSubtitleTrackId_{};
    std::optional<std::int64_t> selectedVideoTrackId_{};
    std::set<std::int64_t> removedExternalTrackIds_{};
    domain::queue::PlaybackQueue queue_{};
    bool queuePlaybackActive_{false};
    std::size_t consecutiveQueueFailures_{0};
    std::vector<IPlaybackServiceObserver*> observers_{};
};

} // namespace aurora::app::playback
