#pragma once

#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/concurrency/IDispatcher.hpp"
#include "aurora/app/concurrency/ThreadAffinity.hpp"
#include "aurora/playback/IVideoRenderer.hpp"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>
#include <cstdint>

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

  public:
    explicit PlaybackViewModel(aurora::app::IPlaybackService* service = nullptr,
                               aurora::app::concurrency::IDispatcher* uiDispatcher = nullptr,
                               QObject* parent = nullptr);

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

    Q_INVOKABLE void openLocalFile(const QString& pathOrUrl);
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void seekAbsoluteMs(qint64 positionMs);
    Q_INVOKABLE void setVolume(double volume01);
    Q_INVOKABLE void setMuted(bool muted);
    Q_INVOKABLE void setSpeed(double speed);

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

  private:
    void applyState(aurora::domain::playback::PlaybackState state);
    void applyPosition(const aurora::domain::playback::PlaybackPosition& pos);
    void applyError(const aurora::domain::errors::Error& err);
    void dispatchToUi(aurora::app::concurrency::Task fn);

    aurora::app::IPlaybackService* service_;
    aurora::app::concurrency::IDispatcher* uiDispatcher_;
    aurora::playback::IVideoRenderer* videoRenderer_{nullptr};
    aurora::app::concurrency::ThreadAffinityChecker uiAffinity_{};

    QString playbackState_{QStringLiteral("Idle")};
    qint64 positionMs_{0};
    qint64 durationMs_{0};
    bool durationKnown_{false};
    double volume_{1.0};
    bool muted_{false};
    double speed_{1.0};
    bool pitchCorrectionSupported_{true};
    bool pitchCorrectionEnabled_{true};
    qint64 selectedAudioTrackId_{-1};
    qint64 selectedSubtitleTrackId_{-1};
    qint64 audioDelayMs_{0};
    qint64 subDelayMs_{0};
    QString errorMessageKey_{};
    QString surfaceNotice_{};
    bool hasVideo_{true};
    QString mediaTitle_{};
    double videoAspectRatio_{16.0 / 9.0};
};

} // namespace aurora::ui::bridge
