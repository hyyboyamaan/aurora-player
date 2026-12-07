#include "aurora/ui/bridge/PlaybackViewModel.hpp"

#include "aurora/domain/media/MediaLocator.hpp"

#include <QFileInfo>
#include <QUrl>
#include <chrono>
#include <utility>

namespace aurora::ui::bridge {

using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;

PlaybackViewModel::PlaybackViewModel(aurora::app::IPlaybackService* service,
                                     aurora::app::concurrency::IDispatcher* uiDispatcher,
                                     QObject* parent)
    : QObject(parent), service_(service), uiDispatcher_(uiDispatcher) {}

void PlaybackViewModel::openLocalFile(const QString& pathOrUrl) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::openLocalFile");
    if (!service_) {
        return;
    }

    QString localPath = pathOrUrl.trimmed();
    const QUrl parsed(localPath);
    if (parsed.isValid() && parsed.isLocalFile()) {
        localPath = parsed.toLocalFile();
    }

    auto locatorRes = MediaLocator::fromLocalPath(localPath.toUtf8().toStdString());
    if (locatorRes.isErr()) {
        postErrorUpdate(locatorRes.error());
        return;
    }

    if (!errorMessageKey_.isEmpty()) {
        errorMessageKey_.clear();
        emit errorMessageKeyChanged();
    }
    setMediaTitle(QFileInfo(localPath).fileName());
    setHasVideo(true);

    aurora::app::PlaybackOpenRequest request{
        .locator = std::move(locatorRes.value()),
        .startPosition = std::nullopt,
        .startPaused = false,
    };
    service_->open(request, [this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
}

void PlaybackViewModel::togglePlayPause() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::togglePlayPause");
    if (playbackState_ == QStringLiteral("Playing")) {
        pause();
    } else {
        play();
    }
}

void PlaybackViewModel::play() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::play");
    if (!service_) {
        return;
    }
    service_->play([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
}

void PlaybackViewModel::pause() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::pause");
    if (!service_) {
        return;
    }
    service_->pause([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
}

void PlaybackViewModel::stop() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::stop");
    if (!service_) {
        return;
    }
    service_->stop([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
}

void PlaybackViewModel::seekAbsoluteMs(qint64 posMs) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::seekAbsoluteMs");
    if (!service_) {
        return;
    }
    aurora::app::PlaybackSeekTarget target{
        .relative = false,
        .exact = false,
        .offset = std::chrono::milliseconds{posMs < 0 ? 0 : posMs},
    };
    service_->seek(target, [this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
}

void PlaybackViewModel::setVolume(double volume01) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setVolume");
    if (!service_) {
        return;
    }
    const auto res = service_->setVolume(volume01);
    if (res.isErr()) {
        postErrorUpdate(res.error());
        return;
    }
    if (volume_ != volume01) {
        volume_ = volume01;
        emit volumeChanged();
    }
}

void PlaybackViewModel::setMuted(bool m) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setMuted");
    if (!service_) {
        return;
    }
    const auto res = service_->setMute(m);
    if (res.isErr()) {
        postErrorUpdate(res.error());
        return;
    }
    if (muted_ != m) {
        muted_ = m;
        emit mutedChanged();
    }
}

void PlaybackViewModel::setSpeed(double s) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setSpeed");
    if (!service_) {
        return;
    }
    const auto res = service_->setSpeed(s);
    if (res.isErr()) {
        postErrorUpdate(res.error());
        return;
    }
    if (speed_ != s) {
        speed_ = s;
        emit speedChanged();
    }
}

void PlaybackViewModel::dispatchToUi(aurora::app::concurrency::Task fn) {
    if (uiDispatcher_ != nullptr && !uiDispatcher_->isCurrentThread()) {
        uiDispatcher_->post(std::move(fn));
        return;
    }
    fn();
}

void PlaybackViewModel::postStateUpdate(PlaybackState state) {
    dispatchToUi([this, state]() { applyState(state); });
}

void PlaybackViewModel::postPositionUpdate(const PlaybackPosition& pos) {
    dispatchToUi([this, pos]() { applyPosition(pos); });
}

void PlaybackViewModel::postErrorUpdate(const Error& err) {
    dispatchToUi([this, err]() { applyError(err); });
}

void PlaybackViewModel::postVolumeUpdate(double volume01) {
    dispatchToUi([this, volume01]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postVolumeUpdate");
        if (volume_ != volume01) {
            volume_ = volume01;
            emit volumeChanged();
        }
    });
}

void PlaybackViewModel::postMuteUpdate(bool m) {
    dispatchToUi([this, m]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postMuteUpdate");
        if (muted_ != m) {
            muted_ = m;
            emit mutedChanged();
        }
    });
}

void PlaybackViewModel::postSpeedUpdate(double s) {
    dispatchToUi([this, s]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postSpeedUpdate");
        if (speed_ != s) {
            speed_ = s;
            emit speedChanged();
        }
    });
}

void PlaybackViewModel::postCapabilitiesUpdate(PlaybackCapabilities caps) {
    dispatchToUi([this, caps]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postCapabilitiesUpdate");
        const bool nextSupported = caps.has(PlaybackCapability::PitchCorrection);
        if (pitchCorrectionSupported_ != nextSupported) {
            pitchCorrectionSupported_ = nextSupported;
            if (!pitchCorrectionSupported_ && pitchCorrectionEnabled_) {
                pitchCorrectionEnabled_ = false;
                emit pitchCorrectionChanged();
            }
            emit capabilitiesChanged();
        }
    });
}

void PlaybackViewModel::postTracksUpdate(const std::vector<TrackInfo>& tracks) {
    dispatchToUi([this, tracks]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postTracksUpdate");
        qint64 nextAudio = -1;
        qint64 nextSub = -1;
        bool nextHasVideo = false;
        for (const auto& t : tracks) {
            if (t.kind == TrackKind::Video) {
                nextHasVideo = true;
            }
            if (!t.isSelected) {
                continue;
            }
            if (t.kind == TrackKind::Audio) {
                nextAudio = static_cast<qint64>(t.id);
            } else if (t.kind == TrackKind::Subtitle) {
                nextSub = static_cast<qint64>(t.id);
            }
        }
        if (!tracks.empty()) {
            hasVideo_ = nextHasVideo;
        }
        if (selectedAudioTrackId_ != nextAudio || selectedSubtitleTrackId_ != nextSub) {
            selectedAudioTrackId_ = nextAudio;
            selectedSubtitleTrackId_ = nextSub;
        }
        emit tracksChanged();
    });
}

void PlaybackViewModel::postAudioDelayUpdate(qint64 delayMs) {
    dispatchToUi([this, delayMs]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postAudioDelayUpdate");
        if (audioDelayMs_ != delayMs) {
            audioDelayMs_ = delayMs;
            emit audioDelayMsChanged();
        }
    });
}

void PlaybackViewModel::postSubDelayUpdate(qint64 delayMs) {
    dispatchToUi([this, delayMs]() {
        AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::postSubDelayUpdate");
        if (subDelayMs_ != delayMs) {
            subDelayMs_ = delayMs;
            emit subDelayMsChanged();
        }
    });
}

void PlaybackViewModel::applyState(PlaybackState state) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::applyState");
    const auto sv = toString(state);
    const QString next = QString::fromUtf8(sv.data(), static_cast<qsizetype>(sv.size()));
    if (playbackState_ != next) {
        playbackState_ = next;
        emit playbackStateChanged();
    }
}

void PlaybackViewModel::applyPosition(const PlaybackPosition& pos) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::applyPosition");
    const qint64 nextPos = static_cast<qint64>(pos.position.count());
    if (positionMs_ != nextPos) {
        positionMs_ = nextPos;
        emit positionMsChanged();
    }
    const bool nextKnown = pos.duration.has_value();
    const qint64 nextDur = nextKnown ? static_cast<qint64>(pos.duration->count()) : 0;
    if (durationKnown_ != nextKnown || durationMs_ != nextDur) {
        durationKnown_ = nextKnown;
        durationMs_ = nextDur;
        emit durationMsChanged();
    }
}

void PlaybackViewModel::applyError(const Error& err) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::applyError");
    // Only user-safe translatable message keys cross the QML bridge (never raw paths).
    const QString next = QString::fromUtf8(err.userMessageKey.data(),
                                           static_cast<qsizetype>(err.userMessageKey.size()));
    if (errorMessageKey_ != next) {
        errorMessageKey_ = next;
        emit errorMessageKeyChanged();
    }
}

} // namespace aurora::ui::bridge
