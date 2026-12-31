#pragma once

#include "aurora/app/IFileOpener.hpp"
#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/ISettingsStore.hpp"
#include "aurora/app/concurrency/IDispatcher.hpp"
#include "aurora/app/concurrency/ThreadAffinity.hpp"
#include "aurora/app/playback/DropProcessor.hpp"
#include "aurora/app/playback/SeekBarModel.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "aurora/playback/IVideoRenderer.hpp"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <thread>

namespace aurora::ui::bridge {

/// Narrow QObject view model bridging QML UI to aurora::app::IPlaybackService.
/// QML never touches backend playback engines or raw domain internals.
class PlaybackViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QString playbackState READ playbackState NOTIFY playbackStateChanged)
    Q_PROPERTY(qint64 positionMs READ positionMs NOTIFY positionMsChanged)
    Q_PROPERTY(qint64 durationMs READ durationMs NOTIFY durationMsChanged)
    Q_PROPERTY(bool durationKnown READ durationKnown NOTIFY durationMsChanged)
    Q_PROPERTY(double volume READ volume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY mutedChanged)
    Q_PROPERTY(double speed READ speed NOTIFY speedChanged)
    Q_PROPERTY(bool clippingWarning READ clippingWarning NOTIFY volumeChanged)
    Q_PROPERTY(
        bool pitchCorrectionSupported READ pitchCorrectionSupported NOTIFY capabilitiesChanged)
    Q_PROPERTY(
        bool pitchCorrectionEnabled READ pitchCorrectionEnabled NOTIFY pitchCorrectionChanged)
    Q_PROPERTY(qint64 selectedAudioTrackId READ selectedAudioTrackId NOTIFY tracksChanged)
    Q_PROPERTY(qint64 selectedSubtitleTrackId READ selectedSubtitleTrackId NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList audioTracks READ audioTracks NOTIFY tracksChanged)
    Q_PROPERTY(QVariantList subtitleTracks READ subtitleTracks NOTIFY tracksChanged)
    Q_PROPERTY(qint64 audioDelayMs READ audioDelayMs NOTIFY audioDelayMsChanged)
    Q_PROPERTY(qint64 subDelayMs READ subDelayMs NOTIFY subDelayMsChanged)
    Q_PROPERTY(qint64 minDelayMs READ minDelayMs CONSTANT)
    Q_PROPERTY(qint64 maxDelayMs READ maxDelayMs CONSTANT)
    Q_PROPERTY(QString errorMessageKey READ errorMessageKey NOTIFY errorMessageKeyChanged)
    Q_PROPERTY(QString surfaceNotice READ surfaceNotice NOTIFY surfaceNoticeChanged)
    Q_PROPERTY(bool hasVideo READ hasVideo WRITE setHasVideo NOTIFY tracksChanged)
    Q_PROPERTY(QString mediaTitle READ mediaTitle WRITE setMediaTitle NOTIFY mediaTitleChanged)
    Q_PROPERTY(double videoAspectRatio READ videoAspectRatio WRITE setVideoAspectRatio NOTIFY
                   videoAspectRatioChanged)
    Q_PROPERTY(bool seekSupported READ seekSupported NOTIFY capabilitiesChanged)
    Q_PROPERTY(bool speedSupported READ speedSupported NOTIFY capabilitiesChanged)
    Q_PROPERTY(int skipForwardSeconds READ skipForwardSeconds WRITE setSkipForwardSeconds NOTIFY
                   skipIntervalsChanged)
    Q_PROPERTY(int skipBackwardSeconds READ skipBackwardSeconds WRITE setSkipBackwardSeconds NOTIFY
                   skipIntervalsChanged)
    Q_PROPERTY(bool exactSeek READ exactSeek WRITE setExactSeek NOTIFY exactSeekChanged)
    Q_PROPERTY(double bufferedProgress READ bufferedProgress WRITE setBufferedProgress NOTIFY
                   bufferedProgressChanged)
    Q_PROPERTY(QVariantList chapterMarkersMs READ chapterMarkersMs WRITE setChapterMarkersMs NOTIFY
                   chapterMarkersChanged)
    Q_PROPERTY(bool showRemainingTime READ showRemainingTime WRITE setShowRemainingTime NOTIFY
                   timeDisplayChanged)
    Q_PROPERTY(QString primaryTimeText READ primaryTimeText NOTIFY timeDisplayChanged)
    Q_PROPERTY(QString secondaryTimeText READ secondaryTimeText NOTIFY timeDisplayChanged)
    Q_PROPERTY(bool scrubbing READ scrubbing NOTIFY scrubbingChanged)
    Q_PROPERTY(double lastControlLatencyMs READ lastControlLatencyMs NOTIFY controlLatencyChanged)
    Q_PROPERTY(QStringList mediaNameFilters READ mediaNameFilters CONSTANT)
    Q_PROPERTY(bool playFirstEnqueueRest READ playFirstEnqueueRest WRITE setPlayFirstEnqueueRest
                   NOTIFY playFirstEnqueueRestChanged)
    Q_PROPERTY(bool historyEnabled READ historyEnabled WRITE setHistoryEnabled NOTIFY
                   historyEnabledChanged)
    Q_PROPERTY(QString inlineErrorMessage READ inlineErrorMessage NOTIFY inlineErrorMessageChanged)
    Q_PROPERTY(QString lastOpenDirectory READ lastOpenDirectory NOTIFY lastOpenDirectoryChanged)
    Q_PROPERTY(bool dropProcessing READ dropProcessing NOTIFY dropProgressChanged)
    Q_PROPERTY(int dropProcessedCount READ dropProcessedCount NOTIFY dropProgressChanged)
    Q_PROPERTY(int dropMediaCount READ dropMediaCount NOTIFY dropProgressChanged)
    Q_PROPERTY(QString dropStatusText READ dropStatusText NOTIFY dropProgressChanged)
    Q_PROPERTY(bool fullscreen READ fullscreen WRITE setFullscreen NOTIFY fullscreenChanged)
    Q_PROPERTY(bool overlayVisible READ overlayVisible NOTIFY overlayStateChanged)
    Q_PROPERTY(bool cursorHidden READ cursorHidden NOTIFY overlayStateChanged)
    Q_PROPERTY(int overlayAutoHideMs READ overlayAutoHideMs WRITE setOverlayAutoHideMs NOTIFY
                   overlayConfigChanged)
    Q_PROPERTY(bool pointerOverControls READ pointerOverControls WRITE setPointerOverControls NOTIFY
                   overlayInteractionChanged)
    Q_PROPERTY(bool menuOrDialogOpen READ menuOrDialogOpen WRITE setMenuOrDialogOpen NOTIFY
                   overlayInteractionChanged)
    Q_PROPERTY(bool abLoopActive READ abLoopActive NOTIFY abLoopChanged)
    Q_PROPERTY(bool abLoopHasA READ abLoopHasA NOTIFY abLoopChanged)
    Q_PROPERTY(QString abLoopAText READ abLoopAText NOTIFY abLoopChanged)
    Q_PROPERTY(QString abLoopBText READ abLoopBText NOTIFY abLoopChanged)
    Q_PROPERTY(QString abLoopBadgeText READ abLoopBadgeText NOTIFY abLoopChanged)
    Q_PROPERTY(bool keyboardFocusInOverlay READ keyboardFocusInOverlay WRITE
                   setKeyboardFocusInOverlay NOTIFY overlayInteractionChanged)
    Q_PROPERTY(bool windowActive READ windowActive WRITE setWindowActive NOTIFY overlayStateChanged)
    Q_PROPERTY(int subtitleBottomMarginPx READ subtitleBottomMarginPx WRITE
                   setSubtitleBottomMarginPx NOTIFY subtitleBottomMarginPxChanged)
    Q_PROPERTY(int userMarginPx READ userMarginPx WRITE setUserMarginPx NOTIFY userMarginPxChanged)
    Q_PROPERTY(double displayRefreshRateHz READ displayRefreshRateHz WRITE setDisplayRefreshRateHz
                   NOTIFY displayRefreshRateHzChanged)

  public:
    explicit PlaybackViewModel(aurora::app::IPlaybackService* service = nullptr,
                               aurora::app::concurrency::IDispatcher* uiDispatcher = nullptr,
                               QObject* parent = nullptr);
    ~PlaybackViewModel() override;

    [[nodiscard]] QString playbackState() const noexcept {
        return playbackState_;
    }
    [[nodiscard]] qint64 positionMs() const noexcept {
        return positionMs_;
    }
    [[nodiscard]] qint64 durationMs() const noexcept {
        return durationMs_;
    }
    [[nodiscard]] bool durationKnown() const noexcept {
        return durationKnown_;
    }
    [[nodiscard]] double volume() const noexcept {
        return volume_;
    }
    [[nodiscard]] bool muted() const noexcept {
        return muted_;
    }
    [[nodiscard]] double speed() const noexcept {
        return speed_;
    }
    [[nodiscard]] bool clippingWarning() const noexcept {
        return volume_ > 1.0;
    }
    [[nodiscard]] bool pitchCorrectionSupported() const noexcept {
        return pitchCorrectionSupported_;
    }
    [[nodiscard]] bool pitchCorrectionEnabled() const noexcept {
        return pitchCorrectionEnabled_;
    }
    [[nodiscard]] qint64 selectedAudioTrackId() const noexcept {
        return selectedAudioTrackId_;
    }
    [[nodiscard]] qint64 selectedSubtitleTrackId() const noexcept {
        return selectedSubtitleTrackId_;
    }
    [[nodiscard]] QVariantList audioTracks() const;
    [[nodiscard]] QVariantList subtitleTracks() const;
    [[nodiscard]] qint64 audioDelayMs() const noexcept {
        return audioDelayMs_;
    }
    [[nodiscard]] qint64 subDelayMs() const noexcept {
        return subDelayMs_;
    }
    [[nodiscard]] qint64 minDelayMs() const noexcept {
        return -60000;
    }
    [[nodiscard]] qint64 maxDelayMs() const noexcept {
        return 60000;
    }
    [[nodiscard]] QString errorMessageKey() const noexcept {
        return errorMessageKey_;
    }
    [[nodiscard]] QString surfaceNotice() const noexcept {
        return surfaceNotice_;
    }
    [[nodiscard]] bool hasVideo() const noexcept {
        return hasVideo_;
    }
    void setHasVideo(bool hasVideo) {
        if (hasVideo_ != hasVideo) {
            hasVideo_ = hasVideo;
            emit tracksChanged();
        }
    }
    [[nodiscard]] QString mediaTitle() const noexcept {
        return mediaTitle_;
    }
    [[nodiscard]] QString currentMediaPath() const noexcept {
        return currentMediaPath_;
    }
    [[nodiscard]] bool abLoopActive() const noexcept {
        return abLoopPhase_ == 2;
    }
    [[nodiscard]] bool abLoopHasA() const noexcept {
        return abLoopPhase_ >= 1;
    }
    [[nodiscard]] QString abLoopAText() const noexcept {
        return abLoopAText_;
    }
    [[nodiscard]] QString abLoopBText() const noexcept {
        return abLoopBText_;
    }
    [[nodiscard]] QString abLoopBadgeText() const noexcept {
        return abLoopBadgeText_;
    }

    Q_INVOKABLE void setAbLoopA();
    Q_INVOKABLE void setAbLoopB();
    Q_INVOKABLE void cycleAbLoop();
    Q_INVOKABLE void clearAbLoop();
    void setMediaTitle(const QString& title) {
        if (mediaTitle_ != title) {
            mediaTitle_ = title;
            emit mediaTitleChanged();
        }
    }
    [[nodiscard]] double videoAspectRatio() const noexcept {
        return videoAspectRatio_;
    }
    void setVideoAspectRatio(double ratio) {
        if (ratio > 0.0 && videoAspectRatio_ != ratio) {
            videoAspectRatio_ = ratio;
            emit videoAspectRatioChanged();
        }
    }
    void setSurfaceNotice(const QString& notice) {
        if (surfaceNotice_ != notice) {
            surfaceNotice_ = notice;
            emit surfaceNoticeChanged();
        }
    }

    void setVideoRenderer(aurora::playback::IVideoRenderer* renderer) noexcept {
        if (videoRenderer_ != renderer) {
            videoRenderer_ = renderer;
            emit videoRendererChanged();
        }
    }
    [[nodiscard]] aurora::playback::IVideoRenderer* videoRenderer() const noexcept {
        return videoRenderer_;
    }

    [[nodiscard]] bool seekSupported() const noexcept {
        return seekSupported_;
    }
    [[nodiscard]] bool speedSupported() const noexcept {
        return speedSupported_;
    }
    [[nodiscard]] int skipForwardSeconds() const noexcept {
        return skipForwardSeconds_;
    }
    void setSkipForwardSeconds(int seconds);
    [[nodiscard]] int skipBackwardSeconds() const noexcept {
        return skipBackwardSeconds_;
    }
    void setSkipBackwardSeconds(int seconds);
    [[nodiscard]] bool exactSeek() const noexcept {
        return exactSeek_;
    }
    void setExactSeek(bool exact);
    [[nodiscard]] double bufferedProgress() const noexcept {
        return bufferedProgress_;
    }
    void setBufferedProgress(double progress01);
    [[nodiscard]] QVariantList chapterMarkersMs() const noexcept {
        return chapterMarkersMs_;
    }
    void setChapterMarkersMs(const QVariantList& markersMs);
    [[nodiscard]] bool showRemainingTime() const noexcept {
        return showRemainingTime_;
    }
    void setShowRemainingTime(bool showRemaining);
    [[nodiscard]] QString primaryTimeText() const;
    [[nodiscard]] QString secondaryTimeText() const;
    [[nodiscard]] bool scrubbing() const noexcept {
        return seekBarModel_.isDragging();
    }
    [[nodiscard]] double lastControlLatencyMs() const noexcept {
        return lastControlLatencyMs_;
    }

    void setFileOpener(aurora::app::IFileOpener* opener) noexcept {
        fileOpener_ = opener;
    }
    void setSettingsStore(aurora::app::ISettingsStore* store);
    void setLogger(aurora::domain::logging::ILogger* logger) noexcept {
        logger_ = logger;
    }
    void setDropLimits(aurora::app::playback::DropLimits limits) noexcept {
        dropLimits_ = limits;
    }

    [[nodiscard]] bool dropProcessing() const noexcept {
        return dropProcessing_;
    }
    [[nodiscard]] int dropProcessedCount() const noexcept {
        return dropProcessedCount_;
    }
    [[nodiscard]] int dropMediaCount() const noexcept {
        return dropMediaCount_;
    }
    [[nodiscard]] QString dropStatusText() const noexcept {
        return dropStatusText_;
    }
    [[nodiscard]] bool fullscreen() const noexcept {
        return fullscreen_;
    }
    void setFullscreen(bool fullscreen);
    [[nodiscard]] bool overlayVisible() const noexcept {
        return overlayVisible_;
    }
    [[nodiscard]] bool cursorHidden() const noexcept {
        return fullscreen_ && !overlayVisible_ && windowActive_;
    }
    [[nodiscard]] int overlayAutoHideMs() const noexcept {
        return overlayAutoHideMs_;
    }
    void setOverlayAutoHideMs(int ms);
    [[nodiscard]] bool pointerOverControls() const noexcept {
        return pointerOverControls_;
    }
    void setPointerOverControls(bool over);
    [[nodiscard]] bool menuOrDialogOpen() const noexcept {
        return menuOrDialogOpen_;
    }
    void setMenuOrDialogOpen(bool open);
    [[nodiscard]] bool keyboardFocusInOverlay() const noexcept {
        return keyboardFocusInOverlay_;
    }
    void setKeyboardFocusInOverlay(bool focused);
    [[nodiscard]] bool windowActive() const noexcept {
        return windowActive_;
    }
    void setWindowActive(bool active);
    [[nodiscard]] int subtitleBottomMarginPx() const noexcept {
        return subtitleBottomMarginPx_;
    }
    void setSubtitleBottomMarginPx(int marginPx);
    [[nodiscard]] int userMarginPx() const noexcept {
        return userMarginPx_;
    }
    void setUserMarginPx(int marginPx);
    [[nodiscard]] double displayRefreshRateHz() const noexcept {
        return displayRefreshRateHz_;
    }
    void setDisplayRefreshRateHz(double hz);
    void setOverlayClock(const aurora::app::IClock* clock) noexcept {
        overlayClock_ = clock;
    }

    [[nodiscard]] QStringList mediaNameFilters() const;
    [[nodiscard]] bool playFirstEnqueueRest() const noexcept {
        return playFirstEnqueueRest_;
    }
    void setPlayFirstEnqueueRest(bool enabled);
    [[nodiscard]] bool historyEnabled() const noexcept {
        return historyEnabled_;
    }
    void setHistoryEnabled(bool enabled);
    [[nodiscard]] QString inlineErrorMessage() const noexcept {
        return inlineErrorMessage_;
    }
    [[nodiscard]] QString lastOpenDirectory() const noexcept {
        return lastOpenDirectory_;
    }

    Q_INVOKABLE void toggleFullscreen();
    Q_INVOKABLE void exitFullscreen();
    Q_INVOKABLE void onUserActivity();
    Q_INVOKABLE void tickOverlayAutoHide();
    Q_INVOKABLE void openLocalFile(const QString& pathOrUrl);
    Q_INVOKABLE void openLocalFiles(const QStringList& pathsOrUrls);
    Q_INVOKABLE void openFolder(const QString& folderPathOrUrl);
    Q_INVOKABLE void requestOpenFiles(bool multiSelect = true);
    Q_INVOKABLE void requestOpenFolder();
    Q_INVOKABLE void handleDroppedUrls(const QStringList& urls);
    Q_INVOKABLE void cancelDropProcessing();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void next();
    Q_INVOKABLE void skipForward();
    Q_INVOKABLE void skipBackward();
    Q_INVOKABLE void seekAbsoluteMs(qint64 positionMs);
    Q_INVOKABLE void seekRelativeMs(qint64 deltaMs);
    Q_INVOKABLE void cycleAudioTrack();
    Q_INVOKABLE void cycleSubtitleTrack();
    Q_INVOKABLE void selectAudioTrack(qint64 trackId);
    Q_INVOKABLE void selectSubtitleTrack(qint64 trackId);
    Q_INVOKABLE void adjustSubDelayMs(qint64 deltaMs);
    Q_INVOKABLE void resetSubDelay();
    Q_INVOKABLE void beginScrub(double ratio01);
    Q_INVOKABLE void updateScrub(double ratio01);
    Q_INVOKABLE void endScrub(double ratio01);
    Q_INVOKABLE void toggleRemainingTime();
    [[nodiscard]] Q_INVOKABLE QString formatPositionMs(qint64 posMs) const;
    Q_INVOKABLE void setVolume(double volume01);
    Q_INVOKABLE void setMuted(bool muted);
    Q_INVOKABLE void setSpeed(double speed);
    Q_INVOKABLE bool setCustomSpeed(double speed);

    // Marshalled property-update hooks called by application event wiring.
    void postStateUpdate(aurora::domain::playback::PlaybackState state);
    void postPositionUpdate(const aurora::domain::playback::PlaybackPosition& pos);
    void postErrorUpdate(const aurora::domain::errors::Error& err);
    void postVolumeUpdate(double volume01);
    void postMuteUpdate(bool muted);
    void postSpeedUpdate(double speed);
    void postCapabilitiesUpdate(aurora::domain::playback::PlaybackCapabilities caps);
    void postTracksUpdate(const std::vector<aurora::domain::playback::TrackInfo>& tracks);
    void postAudioDelayUpdate(qint64 delayMs);
    void postSubDelayUpdate(qint64 delayMs);

  signals:
    void playbackStateChanged();
    void positionMsChanged();
    void durationMsChanged();
    void volumeChanged();
    void mutedChanged();
    void speedChanged();
    void capabilitiesChanged();
    void pitchCorrectionChanged();
    void tracksChanged();
    void audioDelayMsChanged();
    void subDelayMsChanged();
    void errorMessageKeyChanged();
    void surfaceNoticeChanged();
    void videoRendererChanged();
    void mediaTitleChanged();
    void videoAspectRatioChanged();
    void skipIntervalsChanged();
    void exactSeekChanged();
    void bufferedProgressChanged();
    void chapterMarkersChanged();
    void timeDisplayChanged();
    void scrubbingChanged();
    void controlLatencyChanged();
    void playFirstEnqueueRestChanged();
    void historyEnabledChanged();
    void inlineErrorMessageChanged();
    void lastOpenDirectoryChanged();
    void openFileDialogRequested(bool multiSelect, const QStringList& nameFilters,
                                 const QUrl& initialFolder);
    void openFolderDialogRequested(const QUrl& initialFolder);
    void dropProgressChanged();
    void fullscreenChanged();
    void overlayStateChanged();
    void overlayConfigChanged();
    void overlayInteractionChanged();
    void subtitleBottomMarginPxChanged();
    void userMarginPxChanged();
    void abLoopChanged();
    void displayRefreshRateHzChanged();

  private:
    void applyState(aurora::domain::playback::PlaybackState state);
    void syncAbLoopState();
    void applyPosition(const aurora::domain::playback::PlaybackPosition& pos);
    void applyError(const aurora::domain::errors::Error& err);
    void applyDropBatchResult(const aurora::app::playback::DropBatchResult& result,
                              std::size_t rejectedSchemeCount, std::size_t rejectedLongPathCount);
    void setInlineError(const QString& message, const aurora::domain::errors::Error* err = nullptr);
    void rememberDirectoryIfAllowed(const QString& dirPath);
    void openSingleValidatedLocator(const aurora::domain::media::MediaLocator& locator,
                                    const QString& displayTitle);
    void enqueueValidatedLocator(const aurora::domain::media::MediaLocator& locator,
                                 const QString& displayTitle);
    void dispatchToUi(aurora::app::concurrency::Task fn);
    void recordControlLatency(std::chrono::steady_clock::time_point startedAt);

    [[nodiscard]] const aurora::app::IClock* activeOverlayClock() const noexcept {
        return overlayClock_ ? overlayClock_ : seekClock_.get();
    }

    aurora::app::IPlaybackService* service_;
    aurora::app::concurrency::IDispatcher* uiDispatcher_;
    aurora::app::IFileOpener* fileOpener_{nullptr};
    aurora::app::ISettingsStore* settingsStore_{nullptr};
    aurora::domain::logging::ILogger* logger_{nullptr};
    aurora::playback::IVideoRenderer* videoRenderer_{nullptr};
    aurora::app::concurrency::ThreadAffinityChecker uiAffinity_{};
    std::unique_ptr<aurora::app::IClock> seekClock_;
    aurora::app::playback::SeekBarModel seekBarModel_;

    QString playbackState_{QStringLiteral("Idle")};
    qint64 positionMs_{0};
    qint64 durationMs_{0};
    bool durationKnown_{false};
    double volume_{1.0};
    bool muted_{false};
    double speed_{1.0};
    bool seekSupported_{true};
    bool speedSupported_{true};
    bool pitchCorrectionSupported_{true};
    bool pitchCorrectionEnabled_{true};
    int skipForwardSeconds_{10};
    int skipBackwardSeconds_{10};
    bool exactSeek_{false};
    double bufferedProgress_{0.0};
    QVariantList chapterMarkersMs_{};
    bool showRemainingTime_{false};
    double lastControlLatencyMs_{0.0};
    bool playFirstEnqueueRest_{true};
    bool historyEnabled_{false};
    QString inlineErrorMessage_{};
    QString lastOpenDirectory_{};
    std::uint64_t nextItemSeq_{1};
    aurora::app::playback::DropLimits dropLimits_{};
    std::shared_ptr<std::atomic<bool>> dropCancelFlag_{};
    std::thread dropWorker_{};
    std::uint64_t dropGeneration_{0};
    bool dropProcessing_{false};
    int dropProcessedCount_{0};
    int dropMediaCount_{0};
    QString dropStatusText_{};
    bool fullscreen_{false};
    bool overlayVisible_{true};
    int overlayAutoHideMs_{3000};
    int abLoopPhase_{0};
    QString abLoopAText_{QStringLiteral("--:--")};
    QString abLoopBText_{QStringLiteral("--:--")};
    QString abLoopBadgeText_{};
    bool pointerOverControls_{false};
    bool menuOrDialogOpen_{false};
    bool keyboardFocusInOverlay_{false};
    bool windowActive_{true};
    int subtitleBottomMarginPx_{20};
    int userMarginPx_{0};
    double displayRefreshRateHz_{60.0};
    std::int64_t lastActivityMs_{0};
    const aurora::app::IClock* overlayClock_{nullptr};
    qint64 selectedAudioTrackId_{-1};
    qint64 selectedSubtitleTrackId_{-1};
    qint64 audioDelayMs_{0};
    qint64 subDelayMs_{0};
    QString errorMessageKey_{};
    QString surfaceNotice_{};
    bool hasVideo_{true};
    QString mediaTitle_{};
    QString currentMediaPath_{};
    double videoAspectRatio_{16.0 / 9.0};
};

} // namespace aurora::ui::bridge
