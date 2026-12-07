#include "aurora/ui/bridge/PlaybackViewModel.hpp"

#include "aurora/domain/media/MediaLocator.hpp"

#include <QFileInfo>
#include <QUrl>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace aurora::ui::bridge {

using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;

namespace {

class SteadySystemClock final : public aurora::app::IClock {
  public:
    [[nodiscard]] std::int64_t nowEpochMs() const noexcept override {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::system_clock::now().time_since_epoch())
            .count();
    }

    [[nodiscard]] std::int64_t steadyNowMs() const noexcept override {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }
};

constexpr int kMinSkipSeconds = 1;
constexpr int kMaxSkipSeconds = 300;
constexpr double kMinCustomSpeed = 0.25;
constexpr double kMaxCustomSpeed = 4.0;

} // namespace

PlaybackViewModel::PlaybackViewModel(aurora::app::IPlaybackService* service,
                                     aurora::app::concurrency::IDispatcher* uiDispatcher,
                                     QObject* parent)
    : QObject(parent), service_(service), uiDispatcher_(uiDispatcher),
      seekClock_(std::make_unique<SteadySystemClock>()), seekBarModel_(seekClock_.get(), 100) {
    if (service_ != nullptr) {
        const auto caps = service_->capabilities();
        seekSupported_ = caps.has(PlaybackCapability::Seek);
        speedSupported_ = caps.has(PlaybackCapability::Speed);
        pitchCorrectionSupported_ = caps.has(PlaybackCapability::PitchCorrection);
        seekBarModel_.setSeekable(seekSupported_);
    }
}

PlaybackViewModel::~PlaybackViewModel() = default;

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
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    service_->play([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::pause() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::pause");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    service_->pause([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::stop() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::stop");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    service_->stop([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::previous() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::previous");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    service_->previous([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::next() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::next");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_) {
        return;
    }
    service_->next([this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::skipForward() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::skipForward");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_ || !seekSupported_) {
        return;
    }
    aurora::app::PlaybackSeekTarget target{
        .relative = true,
        .exact = exactSeek_,
        .offset = std::chrono::milliseconds{static_cast<std::int64_t>(skipForwardSeconds_) * 1000},
    };
    service_->seek(target, [this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::skipBackward() {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::skipBackward");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_ || !seekSupported_) {
        return;
    }
    aurora::app::PlaybackSeekTarget target{
        .relative = true,
        .exact = exactSeek_,
        .offset =
            std::chrono::milliseconds{-static_cast<std::int64_t>(skipBackwardSeconds_) * 1000},
    };
    service_->seek(target, [this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::seekAbsoluteMs(qint64 posMs) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::seekAbsoluteMs");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_ || !seekSupported_) {
        return;
    }
    aurora::app::PlaybackSeekTarget target{
        .relative = false,
        .exact = exactSeek_,
        .offset = std::chrono::milliseconds{posMs < 0 ? 0 : posMs},
    };
    service_->seek(target, [this](Result<void> res) {
        if (res.isErr()) {
            postErrorUpdate(res.error());
        }
    });
    recordControlLatency(startedAt);
}

void PlaybackViewModel::beginScrub(double ratio01) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::beginScrub");
    const auto startedAt = std::chrono::steady_clock::now();
    seekBarModel_.setSeekable(seekSupported_);
    if (!seekSupported_ || !durationKnown_) {
        return;
    }
    seekBarModel_.beginScrub(ratio01);
    emit scrubbingChanged();
    emit timeDisplayChanged();
    recordControlLatency(startedAt);
}

void PlaybackViewModel::updateScrub(double ratio01) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::updateScrub");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!seekBarModel_.isDragging()) {
        return;
    }
    auto target = seekBarModel_.updateScrub(ratio01);
    emit timeDisplayChanged();
    if (target.has_value() && service_ != nullptr && seekSupported_) {
        target->exact = exactSeek_;
        service_->seek(*target, [this](Result<void> res) {
            if (res.isErr()) {
                postErrorUpdate(res.error());
            }
        });
    }
    recordControlLatency(startedAt);
}

void PlaybackViewModel::endScrub(double ratio01) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::endScrub");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!seekBarModel_.isDragging()) {
        return;
    }
    auto target = seekBarModel_.endScrub(ratio01);
    target.exact = exactSeek_;
    const qint64 nextPos = static_cast<qint64>(target.offset.count());
    if (positionMs_ != nextPos) {
        positionMs_ = nextPos;
        emit positionMsChanged();
    }
    emit scrubbingChanged();
    emit timeDisplayChanged();
    if (service_ != nullptr && seekSupported_) {
        service_->seek(target, [this](Result<void> res) {
            if (res.isErr()) {
                postErrorUpdate(res.error());
            }
        });
    }
    recordControlLatency(startedAt);
}

void PlaybackViewModel::setSkipForwardSeconds(int seconds) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setSkipForwardSeconds");
    const int clamped = std::clamp(seconds, kMinSkipSeconds, kMaxSkipSeconds);
    if (skipForwardSeconds_ != clamped) {
        skipForwardSeconds_ = clamped;
        emit skipIntervalsChanged();
    }
}

void PlaybackViewModel::setSkipBackwardSeconds(int seconds) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setSkipBackwardSeconds");
    const int clamped = std::clamp(seconds, kMinSkipSeconds, kMaxSkipSeconds);
    if (skipBackwardSeconds_ != clamped) {
        skipBackwardSeconds_ = clamped;
        emit skipIntervalsChanged();
    }
}

void PlaybackViewModel::setExactSeek(bool exact) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setExactSeek");
    if (exactSeek_ != exact) {
        exactSeek_ = exact;
        emit exactSeekChanged();
    }
}

void PlaybackViewModel::setBufferedProgress(double progress01) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setBufferedProgress");
    const double clamped = std::isfinite(progress01) ? std::clamp(progress01, 0.0, 1.0) : 0.0;
    if (bufferedProgress_ != clamped) {
        bufferedProgress_ = clamped;
        emit bufferedProgressChanged();
    }
}

void PlaybackViewModel::setChapterMarkersMs(const QVariantList& markersMs) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setChapterMarkersMs");
    if (chapterMarkersMs_ != markersMs) {
        chapterMarkersMs_ = markersMs;
        emit chapterMarkersChanged();
    }
}

void PlaybackViewModel::setShowRemainingTime(bool showRemaining) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setShowRemainingTime");
    if (showRemainingTime_ != showRemaining) {
        showRemainingTime_ = showRemaining;
        emit timeDisplayChanged();
    }
}

void PlaybackViewModel::toggleRemainingTime() {
    setShowRemainingTime(!showRemainingTime_);
}

QString PlaybackViewModel::primaryTimeText() const {
    if (seekBarModel_.isDragging()) {
        return QString::fromStdString(seekBarModel_.currentTimeText());
    }
    if (showRemainingTime_ && durationKnown_) {
        const qint64 remaining = std::max<qint64>(0, durationMs_ - positionMs_);
        return QStringLiteral("-") + formatPositionMs(remaining);
    }
    return formatPositionMs(positionMs_);
}

QString PlaybackViewModel::secondaryTimeText() const {
    if (!durationKnown_) {
        return QStringLiteral("Live");
    }
    return formatPositionMs(durationMs_);
}

QString PlaybackViewModel::formatPositionMs(qint64 posMs) const {
    const auto formatted = aurora::app::playback::formatMediaTime(
        std::chrono::milliseconds{std::max<qint64>(0, posMs)});
    return QString::fromStdString(formatted);
}

void PlaybackViewModel::setVolume(double volume01) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setVolume");
    const auto startedAt = std::chrono::steady_clock::now();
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
    recordControlLatency(startedAt);
}

void PlaybackViewModel::setMuted(bool m) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setMuted");
    const auto startedAt = std::chrono::steady_clock::now();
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
    recordControlLatency(startedAt);
}

void PlaybackViewModel::setSpeed(double s) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setSpeed");
    const auto startedAt = std::chrono::steady_clock::now();
    if (!service_ || !speedSupported_) {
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
    recordControlLatency(startedAt);
}

bool PlaybackViewModel::setCustomSpeed(double speed) {
    AURORA_ASSERT_THREAD_AFFINITY(uiAffinity_, "PlaybackViewModel::setCustomSpeed");
    if (!std::isfinite(speed) || speed < kMinCustomSpeed || speed > kMaxCustomSpeed) {
        return false;
    }
    setSpeed(speed);
    return true;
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
        const bool nextSeek = caps.has(PlaybackCapability::Seek);
        const bool nextSpeed = caps.has(PlaybackCapability::Speed);
        const bool nextPitch = caps.has(PlaybackCapability::PitchCorrection);
        bool changed = false;
        if (seekSupported_ != nextSeek) {
            seekSupported_ = nextSeek;
            seekBarModel_.setSeekable(seekSupported_);
            changed = true;
        }
        if (speedSupported_ != nextSpeed) {
            speedSupported_ = nextSpeed;
            changed = true;
        }
        if (pitchCorrectionSupported_ != nextPitch) {
            pitchCorrectionSupported_ = nextPitch;
            if (!pitchCorrectionSupported_ && pitchCorrectionEnabled_) {
                pitchCorrectionEnabled_ = false;
                emit pitchCorrectionChanged();
            }
            changed = true;
        }
        if (changed) {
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
    seekBarModel_.onEnginePositionChanged(pos);
    bool timeChanged = false;
    if (!seekBarModel_.isDragging()) {
        const qint64 nextPos = static_cast<qint64>(pos.position.count());
        if (positionMs_ != nextPos) {
            positionMs_ = nextPos;
            emit positionMsChanged();
            timeChanged = true;
        }
    }
    const bool nextKnown = pos.duration.has_value();
    const qint64 nextDur = nextKnown ? static_cast<qint64>(pos.duration->count()) : 0;
    if (durationKnown_ != nextKnown || durationMs_ != nextDur) {
        durationKnown_ = nextKnown;
        durationMs_ = nextDur;
        emit durationMsChanged();
        timeChanged = true;
    }
    if (timeChanged) {
        emit timeDisplayChanged();
    }
}

void PlaybackViewModel::recordControlLatency(std::chrono::steady_clock::time_point startedAt) {
    const auto elapsedNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
                               std::chrono::steady_clock::now() - startedAt)
                               .count();
    lastControlLatencyMs_ = static_cast<double>(elapsedNs) / 1'000'000.0;
    emit controlLatencyChanged();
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
