#include "aurora/app/playback/PlaybackService.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <utility>

namespace aurora::app::playback {

namespace {

class EngineCallScope final {
  public:
    EngineCallScope(std::mutex& mutex, bool& inCall, std::thread::id& threadId)
        : mutex_(mutex), inCall_(inCall), threadId_(threadId) {
        std::lock_guard<std::mutex> lock(mutex_);
        inCall_ = true;
        threadId_ = std::this_thread::get_id();
    }
    ~EngineCallScope() {
        std::lock_guard<std::mutex> lock(mutex_);
        inCall_ = false;
        threadId_ = std::thread::id{};
    }
    EngineCallScope(const EngineCallScope&) = delete;
    EngineCallScope& operator=(const EngineCallScope&) = delete;

  private:
    std::mutex& mutex_;
    bool& inCall_;
    std::thread::id& threadId_;
};

std::string hashLocatorKey(std::string_view raw) {
    std::uint64_t h = 14695981039346656037ULL;
    for (const char c : raw) {
        h ^= static_cast<unsigned char>(c);
        h *= 1099511628211ULL;
    }
    std::ostringstream oss;
    oss << std::hex << std::setw(16) << std::setfill('0') << h;
    return oss.str();
}

const char* trackKindKeySuffix(aurora::domain::playback::TrackKind kind) noexcept {
    switch (kind) {
    case aurora::domain::playback::TrackKind::Video:
        return "video";
    case aurora::domain::playback::TrackKind::Audio:
        return "audio";
    case aurora::domain::playback::TrackKind::Subtitle:
        return "subtitle";
    }
    return "audio";
}

} // namespace

using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;

PlaybackService::PlaybackService(aurora::playback::IPlaybackEngine& engine,
                                 concurrency::IDispatcher& uiDispatcher,
                                 storage::IFileSystem& fileSystem, ILogger& logger,
                                 ISettingsStore* settingsStore, const IClock* clock,
                                 std::int64_t settingsThrottleMs)
    : engine_(engine), uiDispatcher_(uiDispatcher), fileSystem_(fileSystem), logger_(logger),
      settingsStore_(settingsStore), clock_(clock),
      settingsThrottleMs_(settingsThrottleMs < 0 ? 0 : settingsThrottleMs) {
    subId_ = engine_.subscribe(this);
    loadPersistedAudioSettings();
}

PlaybackService::~PlaybackService() {
    flushSettings();
    if (subId_ != 0) {
        engine_.unsubscribe(subId_);
        subId_ = 0;
    }
}

void PlaybackService::addObserver(IPlaybackServiceObserver* observer) {
    if (!observer) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (std::find(observers_.begin(), observers_.end(), observer) == observers_.end()) {
        observers_.push_back(observer);
    }
}

void PlaybackService::removeObserver(IPlaybackServiceObserver* observer) {
    std::lock_guard<std::mutex> lock(mutex_);
    observers_.erase(std::remove(observers_.begin(), observers_.end(), observer), observers_.end());
}

void PlaybackService::open(const PlaybackOpenRequest& request, CompletionCallback onDone) {
    openInternal(request, false, std::move(onDone));
}

void PlaybackService::openInternal(const PlaybackOpenRequest& request, bool fromQueue,
                                   CompletionCallback onDone) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        queuePlaybackActive_ = fromQueue;
        if (!fromQueue) {
            consecutiveQueueFailures_ = 0;
        }
    }
    if (request.locator.rawString().empty()) {
        const auto err = makeError(ErrorCode::ConfigurationInvalid, "error.media.invalid_locator",
                                   "empty media locator");
        notifyError(err);
        if (onDone) {
            onDone(Result<void>::err(err));
        }
        return;
    }

    if (request.locator.isLocalPath() && !fileSystem_.exists(request.locator.rawString())) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ++loadGeneration_;
            const auto tr = PlaybackStateMachine::transition(state_, PlaybackEvent::ErrorRaised);
            if (tr.isOk()) {
                state_ = tr.value().to;
            } else {
                state_ = PlaybackState::Error;
            }
        }
        const auto err = makeError(ErrorCode::FileNotFound, "error.file.not_found",
                                   "local media file not found");
        AURORA_LOG_WARN(
            logger_, "app.playback", "failed to open missing local media",
            makeField("path", Sensitive<std::string>(std::string(request.locator.rawString()))));
        notifyState(PlaybackState::Error);
        notifyError(err);
        if (onDone) {
            onDone(Result<void>::err(err));
        }
        if (fromQueue) {
            handleQueueOpenFailure({});
        }
        return;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++loadGeneration_;
        queuePlaybackActive_ = fromQueue;
        if (!fromQueue) {
            consecutiveQueueFailures_ = 0;
        }
        const auto tr = PlaybackStateMachine::transition(state_, PlaybackEvent::LoadRequested);
        if (tr.isErr()) {
            if (onDone) {
                onDone(Result<void>::err(tr.error()));
            }
            return;
        }
        state_ = tr.value().to;
        pendingSeek_.reset();
        tracks_.clear();
        chapters_.clear();
        abLoop_.clear();
        selectedAudioTrackId_.reset();
        selectedSubtitleTrackId_.reset();
        selectedVideoTrackId_.reset();
        removedExternalTrackIds_.clear();
        currentItemKey_ = hashLocatorKey(request.locator.rawString());
        if (!lastLoadedItemKey_.empty() && currentItemKey_ != lastLoadedItemKey_) {
            if (recordHistoryEnabled_) {
                audioDelay_ = loadPersistedDelayPreference(currentItemKey_, true)
                                  .value_or(std::chrono::milliseconds{0});
                subDelay_ = loadPersistedDelayPreference(currentItemKey_, false)
                                .value_or(std::chrono::milliseconds{0});
            } else {
                audioDelay_ = std::chrono::milliseconds{0};
                subDelay_ = std::chrono::milliseconds{0};
            }
            notifyAudioDelay(audioDelay_.count());
            notifySubDelay(subDelay_.count());
        } else if (recordHistoryEnabled_ && lastLoadedItemKey_.empty()) {
            const auto savedAudio = loadPersistedDelayPreference(currentItemKey_, true);
            const auto savedSub = loadPersistedDelayPreference(currentItemKey_, false);
            if (savedAudio.has_value()) {
                audioDelay_ = *savedAudio;
                notifyAudioDelay(audioDelay_.count());
            }
            if (savedSub.has_value()) {
                subDelay_ = *savedSub;
                notifySubDelay(subDelay_.count());
            }
        }
        lastLoadedItemKey_ = currentItemKey_;
        pendingDefaultTrackPolicy_ = true;
        pendingDelayReapply_ = true;
        ++trackListGeneration_;
        position_ = PlaybackPosition::create(
            request.startPosition.value_or(std::chrono::milliseconds{0}), std::nullopt);
    }
    notifyState(PlaybackState::Loading);

    const aurora::playback::LoadOptions opts{
        .startPosition = request.startPosition,
        .startPaused = request.startPaused,
        .hardwareDecode = true,
    };
    Result<void> loadRes = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        (void)engine_.setProperty("ab-loop-a", aurora::playback::PropertyValue{std::string{"no"}});
        (void)engine_.setProperty("ab-loop-b", aurora::playback::PropertyValue{std::string{"no"}});
        loadRes = engine_.load(request.locator, opts);
    }
    if (loadRes.isErr()) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            const auto tr = PlaybackStateMachine::transition(state_, PlaybackEvent::ErrorRaised);
            state_ = tr.isOk() ? tr.value().to : PlaybackState::Error;
        }
        notifyState(PlaybackState::Error);
        notifyError(loadRes.error());
        if (onDone) {
            onDone(loadRes);
        }
        if (fromQueue) {
            handleQueueOpenFailure({});
        }
        return;
    }

    if (onDone) {
        onDone(Result<void>::ok());
    }
}

void PlaybackService::play(CompletionCallback onDone) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == PlaybackState::Playing) {
            if (onDone) {
                onDone(Result<void>::ok());
            }
            return;
        }
        const auto tr = PlaybackStateMachine::transition(state_, PlaybackEvent::PlayRequested);
        if (tr.isErr()) {
            if (onDone) {
                onDone(Result<void>::err(tr.error()));
            }
            return;
        }
    }

    Result<void> res = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        res = engine_.play();
    }
    if (res.isOk()) {
        PlaybackState next = PlaybackState::Playing;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            const auto tr = PlaybackStateMachine::transition(state_, PlaybackEvent::PlayRequested);
            if (tr.isOk()) {
                state_ = tr.value().to;
            }
            next = state_;
        }
        notifyState(next);
    }
    if (onDone) {
        onDone(res);
    }
}

void PlaybackService::pause(CompletionCallback onDone) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == PlaybackState::Paused) {
            if (onDone) {
                onDone(Result<void>::ok());
            }
            return;
        }
        const auto tr = PlaybackStateMachine::transition(state_, PlaybackEvent::PauseRequested);
        if (tr.isErr()) {
            if (onDone) {
                onDone(Result<void>::err(tr.error()));
            }
            return;
        }
    }

    Result<void> res = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        res = engine_.pause();
    }
    if (res.isOk()) {
        PlaybackState next = PlaybackState::Paused;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            const auto tr = PlaybackStateMachine::transition(state_, PlaybackEvent::PauseRequested);
            if (tr.isOk()) {
                state_ = tr.value().to;
            }
            next = state_;
        }
        notifyState(next);
    }
    if (onDone) {
        onDone(res);
    }
}

void PlaybackService::togglePlayPause(CompletionCallback onDone) {
    PlaybackState current{};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        current = state_;
    }
    if (current == PlaybackState::Playing) {
        pause(std::move(onDone));
        return;
    }
    play(std::move(onDone));
}

void PlaybackService::stop(CompletionCallback onDone) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == PlaybackState::Idle) {
            if (onDone) {
                onDone(Result<void>::ok());
            }
            return;
        }
        ++loadGeneration_; // Supersede any pending async load events
        pendingSeek_.reset();
        queuePlaybackActive_ = false;
        consecutiveQueueFailures_ = 0;
        tracks_.clear();
        chapters_.clear();
        abLoop_.clear();
        selectedAudioTrackId_.reset();
        selectedSubtitleTrackId_.reset();
        selectedVideoTrackId_.reset();
        removedExternalTrackIds_.clear();
        currentItemKey_.clear();
        pendingDefaultTrackPolicy_ = false;
        ++trackListGeneration_;
        const auto tr = PlaybackStateMachine::transition(state_, PlaybackEvent::StopRequested);
        if (tr.isErr()) {
            if (onDone) {
                onDone(Result<void>::err(tr.error()));
            }
            return;
        }
    }

    Result<void> res = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        (void)engine_.setProperty("ab-loop-a", aurora::playback::PropertyValue{std::string{"no"}});
        (void)engine_.setProperty("ab-loop-b", aurora::playback::PropertyValue{std::string{"no"}});
        res = engine_.stop();
    }
    if (res.isOk()) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            state_ = PlaybackState::Idle;
            position_ = PlaybackPosition{};
        }
        notifyState(PlaybackState::Idle);
    }
    if (onDone) {
        onDone(res);
    }
}

aurora::playback::SeekRequest
PlaybackService::buildClampedSeekLocked(const PlaybackSeekTarget& target) const noexcept {
    const auto mode = target.relative ? aurora::playback::SeekMode::Relative
                                      : aurora::playback::SeekMode::Absolute;
    const auto precision = target.exact ? aurora::playback::SeekPrecision::Exact
                                        : aurora::playback::SeekPrecision::Keyframe;

    if (!position_.duration.has_value()) {
        // Unknown duration (live/stream): pass through non-negative absolute or relative offset
        const auto passOffset = (!target.relative && target.offset.count() < 0)
                                    ? std::chrono::milliseconds{0}
                                    : target.offset;
        return aurora::playback::SeekRequest{mode, precision, passOffset};
    }

    auto absTarget = target.relative ? (position_.position + target.offset) : target.offset;
    if (absTarget.count() < 0) {
        absTarget = std::chrono::milliseconds{0};
    }
    if (absTarget > *position_.duration) {
        absTarget = *position_.duration;
    }
    return aurora::playback::SeekRequest{
        aurora::playback::SeekMode::Absolute,
        precision,
        absTarget,
    };
}

void PlaybackService::seek(const PlaybackSeekTarget& target, CompletionCallback onDone) {
    if (!engine_.capabilities().has(PlaybackCapability::Seek)) {
        if (onDone) {
            onDone(Result<void>::err(makeError(ErrorCode::PlaybackSeekFailed,
                                               "error.playback.seek_unsupported",
                                               "engine does not support seeking")));
        }
        return;
    }

    aurora::playback::SeekRequest req{};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == PlaybackState::Idle || state_ == PlaybackState::Error) {
            if (onDone) {
                onDone(Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                                   "error.engine.invalid_state",
                                                   "seek() invalid in Idle or Error state")));
            }
            return;
        }
        if (state_ == PlaybackState::Loading) {
            // Queue the seek until load completes
            pendingSeek_ = target;
            if (onDone) {
                onDone(Result<void>::ok());
            }
            return;
        }
        req = buildClampedSeekLocked(target);
    }

    Result<void> res = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        res = engine_.seek(req);
    }
    if (res.isOk()) {
        bool transitionedFromEnded = false;
        std::optional<PlaybackPosition> updatedPosition;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (state_ == PlaybackState::Ended) {
                const auto tr =
                    PlaybackStateMachine::transition(state_, PlaybackEvent::PlayRequested);
                if (tr.isOk()) {
                    state_ = tr.value().to;
                    transitionedFromEnded = true;
                }
            }
            if (req.mode == aurora::playback::SeekMode::Absolute) {
                position_ = PlaybackPosition::create(req.offset, position_.duration);
                updatedPosition = position_;
            }
        }
        if (transitionedFromEnded) {
            notifyState(PlaybackState::Playing);
        }
        if (updatedPosition.has_value()) {
            notifyPosition(*updatedPosition);
        }
    }
    if (onDone) {
        onDone(res);
    }
}

Result<void> PlaybackService::setVolume(double volume01) {
    if (!std::isfinite(volume01)) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.invalid_volume",
                                           "volume must be finite"));
    }

    double prevVolume = 1.0;
    bool allowBoost = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        allowBoost = softBoostEnabled_;
        const double maxCeil = allowBoost ? kMaxSoftBoostVolume01 : kMaxStandardVolume01;
        if (volume01 < kMinVolume01 || volume01 > maxCeil) {
            return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                               "error.playback.invalid_volume",
                                               "volume out of allowed range"));
        }
        prevVolume = volume_;
        volume_ = volume01;
        settingsDirty_ = true;
    }

    Result<void> res = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        res = engine_.setVolume(volume01);
    }
    if (res.isErr()) {
        std::lock_guard<std::mutex> lock(mutex_);
        volume_ = prevVolume;
        return res;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        notifyVolume(volume_);
    }
    persistAudioSettingsIfDue(false);
    return Result<void>::ok();
}

Result<void> PlaybackService::setVolumePercent(double percent) {
    if (!std::isfinite(percent)) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.invalid_volume",
                                           "volume percent must be finite"));
    }
    double maxPercent = 100.0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        maxPercent = softBoostEnabled_ ? 150.0 : 100.0;
    }
    if (percent < 0.0 || percent > maxPercent) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.invalid_volume",
                                           "volume percent out of allowed range"));
    }
    return setVolume(percent / 100.0);
}

Result<void> PlaybackService::setMute(bool muted) {
    bool prevMuted = false;
    double storedVolume = 1.0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        prevMuted = muted_;
        muted_ = muted;
        storedVolume = volume_;
        settingsDirty_ = true;
    }

    Result<void> res = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        if (!muted) {
            res = engine_.setVolume(storedVolume);
            if (res.isOk()) {
                res = engine_.setMute(false);
            }
        } else {
            res = engine_.setMute(true);
        }
    }
    if (res.isErr()) {
        std::lock_guard<std::mutex> lock(mutex_);
        muted_ = prevMuted;
        return res;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        notifyMute(muted_);
    }
    persistAudioSettingsIfDue(false);
    return Result<void>::ok();
}

Result<void> PlaybackService::setSpeed(double speed) {
    if (!std::isfinite(speed) || speed < kMinSpeed || speed > kMaxSpeed) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.invalid_speed",
                                           "speed must be finite and in [0.25, 4.0]"));
    }

    double prevSpeed = 1.0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        prevSpeed = speed_;
        speed_ = speed;
        settingsDirty_ = true;
    }

    Result<void> res = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        res = engine_.setSpeed(speed);
    }
    if (res.isErr()) {
        std::lock_guard<std::mutex> lock(mutex_);
        speed_ = prevSpeed;
        return res;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        notifySpeed(speed_);
    }
    persistAudioSettingsIfDue(false);
    return Result<void>::ok();
}

Result<void> PlaybackService::stepSpeed(int delta) {
    double current = 1.0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        current = speed_;
    }
    std::size_t nearestIdx = 0;
    double bestDiff = std::abs(kSpeedPresets[0] - current);
    for (std::size_t i = 1; i < kSpeedPresets.size(); ++i) {
        const double diff = std::abs(kSpeedPresets[i] - current);
        if (diff < bestDiff) {
            bestDiff = diff;
            nearestIdx = i;
        }
    }
    const auto signedIdx =
        static_cast<std::ptrdiff_t>(nearestIdx) + static_cast<std::ptrdiff_t>(delta);
    const auto clampedIdx = static_cast<std::size_t>(std::clamp<std::ptrdiff_t>(
        signedIdx, 0, static_cast<std::ptrdiff_t>(kSpeedPresets.size() - 1)));
    return setSpeed(kSpeedPresets[clampedIdx]);
}

Result<void> PlaybackService::setSoftBoostEnabled(bool enabled) {
    bool needsVolumeReset = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        softBoostEnabled_ = enabled;
        settingsDirty_ = true;
        if (!enabled && volume_ > kMaxStandardVolume01) {
            needsVolumeReset = true;
        }
    }
    if (needsVolumeReset) {
        const auto res = setVolume(kMaxStandardVolume01);
        if (res.isErr()) {
            return res;
        }
    }
    persistAudioSettingsIfDue(false);
    return Result<void>::ok();
}

Result<void> PlaybackService::setPitchCorrectionEnabled(bool enabled) {
    if (!isPitchCorrectionSupported()) {
        return Result<void>::err(
            makeError(ErrorCode::InternalInvalidState, "error.playback.pitch_unsupported",
                      "pitch correction is not supported by the active playback engine"));
    }

    bool prev = true;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        prev = pitchCorrectionEnabled_;
        pitchCorrectionEnabled_ = enabled;
        settingsDirty_ = true;
    }

    Result<void> res = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        res =
            engine_.setProperty("audio-pitch-correction", aurora::playback::PropertyValue{enabled});
    }
    if (res.isErr()) {
        std::lock_guard<std::mutex> lock(mutex_);
        pitchCorrectionEnabled_ = prev;
        return res;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        notifyPitchCorrection(pitchCorrectionEnabled_);
    }
    persistAudioSettingsIfDue(false);
    return Result<void>::ok();
}

Result<void> PlaybackService::setSubDelay(std::chrono::milliseconds delay) {
    if (delay < kMinDelay || delay > kMaxDelay) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.invalid_delay",
                                           "subtitle delay must be within +/-60000 ms"));
    }

    std::chrono::milliseconds prevDelay{0};
    std::uint64_t expectedGen = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        prevDelay = subDelay_;
        subDelay_ = delay;
        pendingDelayReapply_ = true;
        expectedGen = loadGeneration_;
    }

    Result<void> res = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        res = engine_.setSubtitleDelay(delay);
    }

    std::string itemKeyCopy;
    bool allowHistory = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (loadGeneration_ != expectedGen) {
            return Result<void>::err(
                makeError(ErrorCode::InternalInvalidState, "error.playback.stale_delay",
                          "playback changed while subtitle delay update was in flight"));
        }
        if (res.isErr()) {
            subDelay_ = prevDelay;
            return res;
        }
        notifySubDelay(subDelay_.count());
        itemKeyCopy = currentItemKey_;
        allowHistory = recordHistoryEnabled_;
    }
    if (allowHistory && !itemKeyCopy.empty()) {
        persistDelayPreferenceIfAllowed(itemKeyCopy, false, delay);
    }
    return Result<void>::ok();
}

Result<void> PlaybackService::setSubDelaySeconds(double seconds) {
    if (!std::isfinite(seconds) || seconds < -60.0 || seconds > 60.0) {
        return Result<void>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.playback.invalid_delay",
                      "subtitle delay seconds must be finite and within +/-60.0 s"));
    }
    const auto ms =
        std::chrono::milliseconds{static_cast<std::int64_t>(std::llround(seconds * 1000.0))};
    return setSubDelay(ms);
}

Result<void> PlaybackService::adjustSubDelay(std::chrono::milliseconds delta) {
    std::chrono::milliseconds target{0};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if ((delta.count() > 0 && subDelay_ > kMaxDelay - delta) ||
            (delta.count() < 0 && subDelay_ < kMinDelay - delta)) {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.playback.invalid_delay",
                          "adjusted subtitle delay exceeds +/-60000 ms bounds"));
        }
        target = subDelay_ + delta;
    }
    return setSubDelay(target);
}

Result<void> PlaybackService::resetSubDelay() {
    return setSubDelay(std::chrono::milliseconds{0});
}

Result<void> PlaybackService::setSubtitleMarginY(std::int64_t marginPx) {
    // TODO(106): replace hardcoded 0..500 clamp with a configurable max once Slice 106
    // owns subtitle bottom margin. mpv 0.42 sub-margin-y is unbounded in practice;
    // 500 here is a temporary guard against absurd QML values.
    const std::int64_t clamped = std::clamp<std::int64_t>(marginPx, 0, 500);
    EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
    return engine_.setProperty("sub-margin-y", clamped);
}

Result<void> PlaybackService::setDisplayRefreshRateHz(double hz) {
    if (!std::isfinite(hz) || hz < 10.0 || hz > 500.0) {
        return Result<void>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.playback.invalid_refresh_rate",
                      "display refresh rate must be finite and within 10..500 Hz"));
    }
    // Note: Under vo=libmpv (OpenGL FBO render API embedded in Qt Quick), Qt Quick drives
    // swapchain/vsync via QQuickWindow; display-fps-override hints libmpv frame pacing only.
    EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
    return engine_.setProperty("display-fps-override", hz);
}

Result<void> PlaybackService::setAudioDelay(std::chrono::milliseconds delay) {
    if (delay < kMinDelay || delay > kMaxDelay) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.invalid_delay",
                                           "audio delay must be within +/-60000 ms"));
    }

    std::chrono::milliseconds prevDelay{0};
    std::uint64_t expectedGen = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        prevDelay = audioDelay_;
        audioDelay_ = delay;
        pendingDelayReapply_ = true;
        expectedGen = loadGeneration_;
    }

    Result<void> res = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        res = engine_.setAudioDelay(delay);
    }

    std::string itemKeyCopy;
    bool allowHistory = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (loadGeneration_ != expectedGen) {
            return Result<void>::err(
                makeError(ErrorCode::InternalInvalidState, "error.playback.stale_delay",
                          "playback changed while audio delay update was in flight"));
        }
        if (res.isErr()) {
            audioDelay_ = prevDelay;
            return res;
        }
        notifyAudioDelay(audioDelay_.count());
        itemKeyCopy = currentItemKey_;
        allowHistory = recordHistoryEnabled_;
    }
    if (allowHistory && !itemKeyCopy.empty()) {
        persistDelayPreferenceIfAllowed(itemKeyCopy, true, delay);
    }
    return Result<void>::ok();
}

Result<void> PlaybackService::setAudioDelaySeconds(double seconds) {
    if (!std::isfinite(seconds) || seconds < -60.0 || seconds > 60.0) {
        return Result<void>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.playback.invalid_delay",
                      "audio delay seconds must be finite and within +/-60.0 s"));
    }
    const auto ms =
        std::chrono::milliseconds{static_cast<std::int64_t>(std::llround(seconds * 1000.0))};
    return setAudioDelay(ms);
}

Result<void> PlaybackService::adjustAudioDelay(std::chrono::milliseconds delta) {
    std::chrono::milliseconds target{0};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if ((delta.count() > 0 && audioDelay_ > kMaxDelay - delta) ||
            (delta.count() < 0 && audioDelay_ < kMinDelay - delta)) {
            return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                               "error.playback.invalid_delay",
                                               "adjusted audio delay exceeds +/-60000 ms bounds"));
        }
        target = audioDelay_ + delta;
    }
    return setAudioDelay(target);
}

Result<void> PlaybackService::resetAudioDelay() {
    return setAudioDelay(std::chrono::milliseconds{0});
}

void PlaybackService::reapplyDelaysAfterEngineRecreation() {
    std::chrono::milliseconds aDelay{0};
    std::chrono::milliseconds sDelay{0};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        aDelay = audioDelay_;
        sDelay = subDelay_;
    }
    EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
    (void)engine_.setAudioDelay(aDelay);
    (void)engine_.setSubtitleDelay(sDelay);
}

void PlaybackService::flushSettings() {
    persistAudioSettingsIfDue(true);
}

Result<void> PlaybackService::selectTrack(TrackKind kind, std::optional<std::int64_t> trackId) {
    const auto caps = engine_.capabilities();
    if (kind == TrackKind::Audio && !caps.has(PlaybackCapability::AudioTrackSelect)) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.playback.track_select_unsupported",
                                           "audio track selection is unsupported by engine"));
    }
    if (kind == TrackKind::Subtitle && !caps.has(PlaybackCapability::SubtitleTrackSelect)) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.playback.track_select_unsupported",
                                           "subtitle track selection is unsupported by engine"));
    }

    std::uint64_t expectedTrackGen = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (trackId.has_value()) {
            const auto exactIt =
                std::find_if(tracks_.begin(), tracks_.end(), [&](const TrackInfo& t) {
                    return t.id == *trackId && t.kind == kind;
                });
            if (exactIt == tracks_.end()) {
                const auto anyKindIt =
                    std::find_if(tracks_.begin(), tracks_.end(),
                                 [&](const TrackInfo& t) { return t.id == *trackId; });
                if (anyKindIt != tracks_.end()) {
                    return Result<void>::err(makeError(
                        ErrorCode::PlaybackTrackNotFound, "error.playback.track_wrong_kind",
                        "track id does not match requested track kind"));
                }
                return Result<void>::err(makeError(ErrorCode::PlaybackTrackNotFound,
                                                   "error.playback.track_not_found",
                                                   "unknown or stale track id"));
            }
        }
        expectedTrackGen = trackListGeneration_;
    }

    Result<void> res = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        res = engine_.selectTrack(kind, trackId);
    }
    if (res.isErr()) {
        return res;
    }

    std::string itemKeyCopy;
    bool allowHistory = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (trackId.has_value() && trackListGeneration_ != expectedTrackGen) {
            const bool stillPresent =
                std::any_of(tracks_.begin(), tracks_.end(),
                            [&](const TrackInfo& t) { return t.id == *trackId && t.kind == kind; });
            if (!stillPresent) {
                return Result<void>::err(
                    makeError(ErrorCode::PlaybackTrackNotFound, "error.playback.track_stale",
                              "track disappeared while selection was in flight"));
            }
        }

        switch (kind) {
        case TrackKind::Audio:
            selectedAudioTrackId_ = trackId;
            break;
        case TrackKind::Subtitle:
            selectedSubtitleTrackId_ = trackId;
            break;
        case TrackKind::Video:
            selectedVideoTrackId_ = trackId;
            break;
        }
        syncSelectedFlagsLocked();
        notifyTracks(tracks_);
        notifySelectedTracks();
        itemKeyCopy = currentItemKey_;
        allowHistory = recordHistoryEnabled_;
    }

    if (allowHistory && !itemKeyCopy.empty()) {
        persistTrackPreferenceIfAllowed(itemKeyCopy, kind, trackId);
    }
    return Result<void>::ok();
}

void PlaybackService::setPreferredAudioLanguage(std::string language) {
    std::lock_guard<std::mutex> lock(mutex_);
    preferredAudioLanguage_ = std::move(language);
}

void PlaybackService::setPreferredSubtitleLanguage(std::string language) {
    std::lock_guard<std::mutex> lock(mutex_);
    preferredSubtitleLanguage_ = std::move(language);
}

void PlaybackService::setRecordHistoryEnabled(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    recordHistoryEnabled_ = enabled;
}

void PlaybackService::setSubtitleFallbackCodepage(std::string codepage) {
    std::lock_guard<std::mutex> lock(mutex_);
    subtitleFallbackCodepage_ = std::move(codepage);
}

void PlaybackService::setSubtitleAutoDiscoveryEnabled(bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    subtitleAutoDiscoveryEnabled_ = enabled;
}

void PlaybackService::addExternalSubtitle(const MediaLocator& subtitleLocator, bool selectNow,
                                          CompletionCallback onDone) {
    if (!engine_.capabilities().has(PlaybackCapability::ExternalSubtitles)) {
        if (onDone) {
            onDone(Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.subtitle.unsupported",
                                               "external subtitles are unsupported by engine")));
        }
        return;
    }

    if (!subtitleLocator.isLocalPath() ||
        !isAllowedSubtitleExtension(subtitleLocator.rawString())) {
        if (onDone) {
            onDone(Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                               "error.subtitle.unsupported_extension",
                                               "unsupported subtitle file extension")));
        }
        return;
    }

    if (!fileSystem_.exists(subtitleLocator.rawString())) {
        if (onDone) {
            onDone(Result<void>::err(makeError(ErrorCode::FileNotFound, "error.subtitle.unreadable",
                                               "external subtitle file not found")));
        }
        return;
    }

    const auto readRes = fileSystem_.readFile(subtitleLocator.rawString());
    if (readRes.isErr()) {
        if (onDone) {
            onDone(
                Result<void>::err(makeError(ErrorCode::FileReadFailed, "error.subtitle.unreadable",
                                            "failed to read external subtitle file")));
        }
        return;
    }

    const std::string& bytes = readRes.value();
    if (bytes.empty()) {
        if (onDone) {
            onDone(
                Result<void>::err(makeError(ErrorCode::ConfigurationInvalid, "error.subtitle.empty",
                                            "external subtitle file is empty")));
        }
        return;
    }
    if (bytes.size() > kMaxExternalSubtitleBytes) {
        if (onDone) {
            onDone(Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                               "error.subtitle.too_large",
                                               "external subtitle file exceeds 10 MB cap")));
        }
        return;
    }

    std::string fallbackCodepageCopy;
    std::uint64_t expectedGen = 0;
    std::optional<std::int64_t> priorSubId;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ != PlaybackState::Playing && state_ != PlaybackState::Paused &&
            state_ != PlaybackState::Buffering) {
            if (onDone) {
                onDone(Result<void>::err(
                    makeError(ErrorCode::InternalInvalidState, "error.engine.invalid_state",
                              "cannot add external subtitle in current playback state")));
            }
            return;
        }
        fallbackCodepageCopy = subtitleFallbackCodepage_;
        expectedGen = loadGeneration_;
        priorSubId = selectedSubtitleTrackId_;
        lastSubtitleWarningKey_.clear();
    }

    const auto enc = detectSubtitleEncoding(bytes, fallbackCodepageCopy);
    if (enc.isBinary) {
        if (onDone) {
            onDone(Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                               "error.subtitle.binary_file",
                                               "external subtitle file appears to be binary")));
        }
        return;
    }
    if (enc.poorDecodeWarning) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            lastSubtitleWarningKey_ = enc.warningKey;
        }
        AURORA_LOG_WARN(logger_, "app.playback",
                        "external subtitle decoded with high replacement-character ratio");
    }

    Result<void> engRes = Result<void>::ok();
    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        engRes = engine_.addExternalSubtitle(subtitleLocator);
    }

    bool superseded = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (loadGeneration_ != expectedGen) {
            superseded = true;
        }
    }
    if (superseded) {
        AURORA_LOG_DEBUG(logger_, "app.playback",
                         "discarding stale addExternalSubtitle result after media stop/reopen");
        if (onDone) {
            onDone(Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.subtitle.stale_load",
                                               "media changed while adding external subtitle")));
        }
        return;
    }

    if (engRes.isErr()) {
        if (onDone) {
            onDone(engRes);
        }
        return;
    }

    if (!selectNow) {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        (void)engine_.selectTrack(TrackKind::Subtitle, priorSubId);
        std::lock_guard<std::mutex> lock(mutex_);
        selectedSubtitleTrackId_ = priorSubId;
        syncSelectedFlagsLocked();
        notifyTracks(tracks_);
        notifySelectedTracks();
    }

    if (onDone) {
        onDone(Result<void>::ok());
    }
}

Result<void> PlaybackService::removeExternalSubtitle(std::int64_t trackId) {
    bool wasSelected = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto it = std::find_if(tracks_.begin(), tracks_.end(), [&](const TrackInfo& t) {
            return t.id == trackId && t.kind == TrackKind::Subtitle && t.isExternal;
        });
        if (it == tracks_.end()) {
            return Result<void>::err(makeError(ErrorCode::PlaybackTrackNotFound,
                                               "error.playback.track_not_found",
                                               "external subtitle track not found"));
        }
        wasSelected =
            selectedSubtitleTrackId_.has_value() && (*selectedSubtitleTrackId_ == trackId);
        tracks_.erase(it);
        removedExternalTrackIds_.insert(trackId);
        if (wasSelected) {
            selectedSubtitleTrackId_.reset();
        }
        ++trackListGeneration_;
        syncSelectedFlagsLocked();
        notifyTracks(tracks_);
        notifySelectedTracks();
    }

    if (wasSelected) {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        return engine_.selectTrack(TrackKind::Subtitle, std::nullopt);
    }
    return Result<void>::ok();
}

Result<std::uint64_t> PlaybackService::enqueue(MediaItem item) {
    std::lock_guard<std::mutex> lock(mutex_);
    return Result<std::uint64_t>::ok(queue_.add(std::move(item)));
}

Result<void> PlaybackService::removeFromQueue(std::size_t index) {
    bool needStop = false;
    std::optional<MediaLocator> nextToOpen;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto oldCurrent = queue_.currentIndex();
        const bool removingCurrent = oldCurrent.has_value() && (*oldCurrent == index);
        const auto res = queue_.removeAt(index);
        if (res.isErr()) {
            return res;
        }
        if (removingCurrent && queuePlaybackActive_) {
            if (const auto* entry = queue_.currentEntry()) {
                nextToOpen = entry->item.locator();
            } else {
                needStop = true;
            }
        }
    }
    if (nextToOpen.has_value()) {
        openInternal(PlaybackOpenRequest{*nextToOpen}, true, {});
    } else if (needStop) {
        stop({});
    }
    return Result<void>::ok();
}

Result<void> PlaybackService::moveQueueItem(std::size_t fromIndex, std::size_t toIndex) {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.move(fromIndex, toIndex);
}

void PlaybackService::clearQueue() {
    bool needStop = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        queue_.clear();
        needStop = queuePlaybackActive_ && state_ != PlaybackState::Idle;
        queuePlaybackActive_ = false;
        consecutiveQueueFailures_ = 0;
    }
    if (needStop) {
        stop({});
    }
}

void PlaybackService::playQueueIndex(std::size_t index, CompletionCallback onDone) {
    std::optional<MediaLocator> loc;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const auto res = queue_.setCurrentIndex(index);
        if (res.isErr()) {
            if (onDone) {
                onDone(res);
            }
            return;
        }
        consecutiveQueueFailures_ = 0;
        if (const auto* entry = queue_.currentEntry()) {
            loc = entry->item.locator();
        }
    }
    if (loc.has_value()) {
        openInternal(PlaybackOpenRequest{*loc}, true, std::move(onDone));
    }
}

void PlaybackService::openCurrentQueueItem(CompletionCallback onDone) {
    std::optional<MediaLocator> loc;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (queue_.empty()) {
            if (onDone) {
                onDone(
                    Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                                "error.queue.empty", "playback queue is empty")));
            }
            return;
        }
        if (!queue_.currentIndex().has_value()) {
            (void)queue_.setCurrentIndex(0);
        }
        consecutiveQueueFailures_ = 0;
        if (const auto* entry = queue_.currentEntry()) {
            loc = entry->item.locator();
        }
    }
    if (loc.has_value()) {
        openInternal(PlaybackOpenRequest{*loc}, true, std::move(onDone));
    }
}

void PlaybackService::setRepeatMode(aurora::domain::queue::RepeatMode mode) {
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.setRepeatMode(mode);
}

aurora::domain::queue::RepeatMode PlaybackService::repeatMode() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.repeatMode();
}

void PlaybackService::next(CompletionCallback onDone) {
    std::optional<MediaLocator> loc;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        consecutiveQueueFailures_ = 0;
        const auto nextIdx = queue_.next();
        if (nextIdx.has_value()) {
            if (const auto* entry = queue_.currentEntry()) {
                loc = entry->item.locator();
            }
        }
    }
    if (loc.has_value()) {
        openInternal(PlaybackOpenRequest{*loc}, true, std::move(onDone));
        return;
    }
    stop(std::move(onDone));
}

void PlaybackService::previous(CompletionCallback onDone) {
    std::optional<MediaLocator> loc;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        consecutiveQueueFailures_ = 0;
        const auto prevIdx = queue_.previous();
        if (prevIdx.has_value()) {
            if (const auto* entry = queue_.currentEntry()) {
                loc = entry->item.locator();
            }
        }
    }
    if (loc.has_value()) {
        openInternal(PlaybackOpenRequest{*loc}, true, std::move(onDone));
        return;
    }
    if (onDone) {
        onDone(Result<void>::ok());
    }
}

void PlaybackService::handleQueueOpenFailure(CompletionCallback onDone) {
    std::optional<MediaLocator> nextLoc;
    bool allFailed = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!queuePlaybackActive_ || queue_.empty()) {
            return;
        }
        ++consecutiveQueueFailures_;
        if (consecutiveQueueFailures_ >= queue_.size()) {
            allFailed = true;
            queuePlaybackActive_ = false;
        } else {
            const auto nextIdx = queue_.next();
            if (nextIdx.has_value()) {
                if (const auto* entry = queue_.currentEntry()) {
                    nextLoc = entry->item.locator();
                }
            }
        }
    }

    if (allFailed) {
        const auto err = makeError(ErrorCode::PlaybackOpenFailed, "error.queue.all_items_failed",
                                   "all items in playback queue failed to open");
        notifyError(err);
        if (onDone) {
            onDone(Result<void>::err(err));
        }
        return;
    }
    if (nextLoc.has_value()) {
        openInternal(PlaybackOpenRequest{*nextLoc}, true, std::move(onDone));
    }
}

PlaybackState PlaybackService::state() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

PlaybackPosition PlaybackService::position() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return position_;
}

PlaybackCapabilities PlaybackService::capabilities() const noexcept {
    return engine_.capabilities();
}

std::vector<TrackInfo> PlaybackService::tracks() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return tracks_;
}

std::vector<ChapterInfo> PlaybackService::chapters() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return chapters_;
}

domain::errors::Result<void> PlaybackService::jumpToChapter(std::size_t index) {
    std::chrono::milliseconds targetMs{0};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (index >= chapters_.size()) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.playback.no_chapter",
                                               "Chapter index out of range", false));
        }
        targetMs = chapters_[index].startTime;
    }
    seek(PlaybackSeekTarget{false, true, targetMs}, [](Result<void>) {});
    return Result<void>::ok();
}

domain::errors::Result<void> PlaybackService::nextChapter() {
    std::size_t targetIdx = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (chapters_.empty()) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.playback.no_chapter", "No chapters available",
                                               false));
        }
        const auto cur = currentChapterIndex(chapters_, position_.position);
        targetIdx = cur.has_value() ? std::min(*cur + 1, chapters_.size() - 1) : 0;
    }
    return jumpToChapter(targetIdx);
}

domain::errors::Result<void> PlaybackService::previousChapter() {
    std::size_t targetIdx = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (chapters_.empty()) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.playback.no_chapter", "No chapters available",
                                               false));
        }
        const auto cur = currentChapterIndex(chapters_, position_.position);
        if (!cur.has_value()) {
            targetIdx = 0;
        } else if (*cur > 0 &&
                   (position_.position - chapters_[*cur].startTime) <= std::chrono::seconds{3}) {
            targetIdx = *cur - 1;
        } else {
            targetIdx = *cur;
        }
    }
    return jumpToChapter(targetIdx);
}

domain::errors::Result<void> PlaybackService::frameStepForward() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!engine_.capabilities().has(PlaybackCapability::FrameStep)) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.playback.unsupported",
                                               "Frame step unsupported", false));
        }
        if (state_ == PlaybackState::Playing) {
            state_ = PlaybackState::Paused;
            notifyState(state_);
        }
    }
    EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
    return engine_.frameStepForward();
}

domain::errors::Result<void> PlaybackService::frameStepBackward() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!engine_.capabilities().has(PlaybackCapability::FrameStep)) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.playback.unsupported",
                                               "Frame step unsupported", false));
        }
        if (state_ == PlaybackState::Playing) {
            state_ = PlaybackState::Paused;
            notifyState(state_);
        }
    }
    EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
    return engine_.frameStepBackward();
}

void PlaybackService::syncAbLoopToEngine(const AbLoopState& st) {
    const aurora::playback::PropertyValue valA =
        st.pointA.has_value()
            ? aurora::playback::PropertyValue{static_cast<double>(st.pointA->count()) / 1000.0}
            : aurora::playback::PropertyValue{std::string{"no"}};
    const aurora::playback::PropertyValue valB =
        st.pointB.has_value()
            ? aurora::playback::PropertyValue{static_cast<double>(st.pointB->count()) / 1000.0}
            : aurora::playback::PropertyValue{std::string{"no"}};
    EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
    (void)engine_.setProperty("ab-loop-a", valA);
    (void)engine_.setProperty("ab-loop-b", valB);
}

domain::errors::Result<void> PlaybackService::setAbLoopA() {
    AbLoopState st{};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == PlaybackState::Idle || state_ == PlaybackState::Error) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.playback.ab_loop_no_media",
                                               "cannot set A-B loop without active media"));
        }
        const auto res = abLoop_.setA(position_.position, position_.duration);
        if (res.isErr()) {
            return res;
        }
        st = abLoop_.state();
    }
    syncAbLoopToEngine(st);
    return Result<void>::ok();
}

domain::errors::Result<void> PlaybackService::setAbLoopB() {
    AbLoopState st{};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == PlaybackState::Idle || state_ == PlaybackState::Error) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.playback.ab_loop_no_media",
                                               "cannot set A-B loop without active media"));
        }
        const auto res = abLoop_.setB(position_.position, position_.duration);
        if (res.isErr()) {
            return res;
        }
        st = abLoop_.state();
    }
    syncAbLoopToEngine(st);
    return Result<void>::ok();
}

domain::errors::Result<void> PlaybackService::cycleAbLoop() {
    AbLoopState st{};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (state_ == PlaybackState::Idle || state_ == PlaybackState::Error) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.playback.ab_loop_no_media",
                                               "cannot cycle A-B loop without active media"));
        }
        const auto res = abLoop_.cycle(position_.position, position_.duration);
        if (res.isErr()) {
            return res;
        }
        st = abLoop_.state();
    }
    syncAbLoopToEngine(st);
    return Result<void>::ok();
}

void PlaybackService::clearAbLoop() {
    AbLoopState st{};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        abLoop_.clear();
        st = abLoop_.state();
    }
    syncAbLoopToEngine(st);
}

AbLoopState PlaybackService::abLoopState() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return abLoop_.state();
}

std::uint64_t PlaybackService::currentLoadGeneration() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return loadGeneration_;
}

bool PlaybackService::reentrantDeliveryDetected() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return reentrantDeliveryDetected_;
}

void PlaybackService::onEngineEvent(const aurora::playback::EngineEvent& event) {
    std::uint64_t gen = 0;
    bool isReentrant = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (inEngineCall_ && engineCallThread_ == std::this_thread::get_id()) {
            reentrantDeliveryDetected_ = true;
            isReentrant = true;
        } else {
            gen = loadGeneration_;
        }
    }
    if (isReentrant) {
        AURORA_LOG_ERROR(logger_, "app.playback",
                         "re-entrant engine event delivery detected during active engine call");
        notifyError(makeError(ErrorCode::InternalInvalidState, "error.engine.reentrant_delivery",
                              "engine delivered event re-entrantly during command call"));
        return;
    }
    onEngineEventForGeneration(gen, event);
}

void PlaybackService::onEngineEventForGeneration(std::uint64_t generationId,
                                                 const aurora::playback::EngineEvent& event) {
    std::optional<aurora::playback::SeekRequest> seekToDispatch;
    std::vector<PendingTrackSelection> trackSelectionsToDispatch;
    bool reapplyDelays = false;
    PendingQueueAction queueAction{};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (generationId != loadGeneration_) {
            AURORA_LOG_DEBUG(logger_, "app.playback",
                             "ignoring stale engine event from superseded load generation");
            return;
        }
        handleEventLocked(event, seekToDispatch, trackSelectionsToDispatch, reapplyDelays,
                          queueAction);
    }

    for (const auto& sel : trackSelectionsToDispatch) {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        (void)engine_.selectTrack(sel.kind, sel.trackId);
    }

    if (reapplyDelays) {
        reapplyDelaysAfterEngineRecreation();
    }

    if (queueAction.restartInPlace) {
        Result<void> seekRes = Result<void>::ok();
        {
            EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
            seekRes = engine_.seek(aurora::playback::SeekRequest{
                aurora::playback::SeekMode::Absolute,
                aurora::playback::SeekPrecision::Keyframe,
                std::chrono::milliseconds{0},
            });
        }
        if (seekRes.isOk()) {
            PlaybackPosition updated{};
            {
                std::lock_guard<std::mutex> lock(mutex_);
                position_ =
                    PlaybackPosition::create(std::chrono::milliseconds{0}, position_.duration);
                updated = position_;
            }
            notifyPosition(updated);
        }
    } else if (queueAction.openLocator.has_value()) {
        openInternal(PlaybackOpenRequest{*queueAction.openLocator}, true, {});
    }

    if (seekToDispatch.has_value()) {
        Result<void> res = Result<void>::ok();
        {
            EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
            res = engine_.seek(*seekToDispatch);
        }
        if (res.isOk() && seekToDispatch->mode == aurora::playback::SeekMode::Absolute) {
            PlaybackPosition updated{};
            {
                std::lock_guard<std::mutex> lock(mutex_);
                position_ = PlaybackPosition::create(seekToDispatch->offset, position_.duration);
                updated = position_;
            }
            notifyPosition(updated);
        }
    }
}

void PlaybackService::handleEventLocked(
    const aurora::playback::EngineEvent& event,
    std::optional<aurora::playback::SeekRequest>& seekToDispatch,
    std::vector<PendingTrackSelection>& trackSelectionsToDispatch, bool& reapplyDelays,
    PendingQueueAction& queueAction) {
    if (const auto* sc = std::get_if<aurora::playback::events::StateChanged>(&event)) {
        if (state_ != sc->current) {
            state_ = sc->current;
            notifyState(state_);
        }
        if (state_ == PlaybackState::Playing || state_ == PlaybackState::Paused) {
            consecutiveQueueFailures_ = 0;
        }
        if ((state_ == PlaybackState::Playing || state_ == PlaybackState::Paused) &&
            pendingDelayReapply_) {
            pendingDelayReapply_ = false;
            reapplyDelays = true;
        }
        if ((state_ == PlaybackState::Playing || state_ == PlaybackState::Paused) &&
            pendingSeek_.has_value()) {
            const auto queued = *pendingSeek_;
            pendingSeek_.reset();
            seekToDispatch = buildClampedSeekLocked(queued);
        }
    } else if (const auto* pc = std::get_if<aurora::playback::events::PositionChanged>(&event)) {
        position_ = pc->position;
        notifyPosition(position_);
        if (const auto wrapTarget = abLoop_.shouldWrapToA(position_.position);
            wrapTarget.has_value()) {
            seekToDispatch =
                aurora::playback::SeekRequest{aurora::playback::SeekMode::Absolute,
                                              aurora::playback::SeekPrecision::Exact, *wrapTarget};
        }
    } else if (const auto* dc = std::get_if<aurora::playback::events::DurationChanged>(&event)) {
        position_ = PlaybackPosition::create(position_.position, dc->duration);
        notifyPosition(position_);
    } else if (const auto* tc = std::get_if<aurora::playback::events::TracksChanged>(&event)) {
        if (state_ == PlaybackState::Idle) {
            return;
        }
        ++trackListGeneration_;
        tracks_.clear();
        chapters_.clear();
        abLoop_.clear();
        tracks_.reserve(tc->tracks.size());
        for (const auto& t : tc->tracks) {
            if (t.isExternal && removedExternalTrackIds_.count(t.id) > 0) {
                continue;
            }
            tracks_.push_back(t);
        }

        auto validateExisting = [&](TrackKind kind, std::optional<std::int64_t>& sel) {
            if (!sel.has_value()) {
                return;
            }
            const bool stillValid =
                std::any_of(tracks_.begin(), tracks_.end(),
                            [&](const TrackInfo& t) { return t.kind == kind && t.id == *sel; });
            if (!stillValid) {
                sel.reset();
            }
        };
        validateExisting(TrackKind::Audio, selectedAudioTrackId_);
        validateExisting(TrackKind::Subtitle, selectedSubtitleTrackId_);
        validateExisting(TrackKind::Video, selectedVideoTrackId_);

        // Reflect newly added external subtitle selection when engine marks an external track
        // selected
        for (const auto& t : tracks_) {
            if (t.kind == TrackKind::Subtitle && t.isExternal && t.isSelected) {
                selectedSubtitleTrackId_ = t.id;
                break;
            }
        }

        if (pendingDefaultTrackPolicy_) {
            pendingDefaultTrackPolicy_ = false;
            auto applyPolicyForKind = [&](TrackKind kind, std::optional<std::int64_t>& sel) {
                if (sel.has_value()) {
                    return;
                }
                if (recordHistoryEnabled_ && !currentItemKey_.empty()) {
                    const auto saved = loadPersistedTrackPreference(currentItemKey_, kind);
                    if (saved.has_value()) {
                        const bool exists =
                            std::any_of(tracks_.begin(), tracks_.end(), [&](const TrackInfo& t) {
                                return t.kind == kind && t.id == *saved;
                            });
                        if (exists) {
                            sel = saved;
                            trackSelectionsToDispatch.push_back(PendingTrackSelection{kind, sel});
                            return;
                        }
                    }
                }
                const auto resolved = resolveDefaultTrackLocked(kind);
                if (resolved.has_value()) {
                    sel = resolved;
                    trackSelectionsToDispatch.push_back(PendingTrackSelection{kind, sel});
                } else if (kind == TrackKind::Subtitle) {
                    // Explicit off when no subtitle tier matched
                    trackSelectionsToDispatch.push_back(PendingTrackSelection{kind, std::nullopt});
                }
            };
            applyPolicyForKind(TrackKind::Audio, selectedAudioTrackId_);
            applyPolicyForKind(TrackKind::Subtitle, selectedSubtitleTrackId_);
            applyPolicyForKind(TrackKind::Video, selectedVideoTrackId_);
        }

        syncSelectedFlagsLocked();
        notifyTracks(tracks_);
        notifySelectedTracks();
    } else if (const auto* cc = std::get_if<aurora::playback::events::ChaptersChanged>(&event)) {
        chapters_ = cc->chapters;
        notifyChapters(chapters_);
    } else if (const auto* propChanged =
                   std::get_if<aurora::playback::events::PropertyChanged>(&event)) {
        if (propChanged->name == "volume") {
            if (const auto* val = std::get_if<double>(&propChanged->value)) {
                if (std::isfinite(*val) && *val >= kMinVolume01 && *val <= kMaxSoftBoostVolume01) {
                    if (std::abs(*val - volume_) >= 1e-9) {
                        volume_ = *val;
                        settingsDirty_ = true;
                        notifyVolume(volume_);
                    }
                }
            }
        } else if (propChanged->name == "mute") {
            if (const auto* val = std::get_if<bool>(&propChanged->value)) {
                if (*val != muted_) {
                    muted_ = *val;
                    settingsDirty_ = true;
                    notifyMute(muted_);
                }
            }
        } else if (propChanged->name == "speed") {
            if (const auto* val = std::get_if<double>(&propChanged->value)) {
                if (std::isfinite(*val) && *val >= kMinSpeed && *val <= kMaxSpeed) {
                    if (std::abs(*val - speed_) >= 1e-9) {
                        speed_ = *val;
                        settingsDirty_ = true;
                        notifySpeed(speed_);
                    }
                }
            }
        } else if (propChanged->name == "audio-pitch-correction") {
            if (const auto* val = std::get_if<bool>(&propChanged->value)) {
                if (*val != pitchCorrectionEnabled_) {
                    pitchCorrectionEnabled_ = *val;
                    settingsDirty_ = true;
                    notifyPitchCorrection(pitchCorrectionEnabled_);
                }
            }
        } else if (propChanged->name == "audio-delay") {
            if (const auto* val = std::get_if<double>(&propChanged->value)) {
                if (std::isfinite(*val) && *val >= -60.0 && *val <= 60.0) {
                    const auto ms = std::chrono::milliseconds{
                        static_cast<std::int64_t>(std::llround(*val * 1000.0))};
                    if (ms != audioDelay_) {
                        audioDelay_ = ms;
                        notifyAudioDelay(audioDelay_.count());
                    }
                }
            }
        } else if (propChanged->name == "sub-delay") {
            if (const auto* val = std::get_if<double>(&propChanged->value)) {
                if (std::isfinite(*val) && *val >= -60.0 && *val <= 60.0) {
                    const auto ms = std::chrono::milliseconds{
                        static_cast<std::int64_t>(std::llround(*val * 1000.0))};
                    if (ms != subDelay_) {
                        subDelay_ = ms;
                        notifySubDelay(subDelay_.count());
                    }
                }
            }
        }
    } else if (const auto* err = std::get_if<aurora::playback::events::Error>(&event)) {
        state_ = PlaybackState::Error;
        notifyState(state_);
        notifyError(err->error.error);
        if (queuePlaybackActive_ && !queue_.empty()) {
            ++consecutiveQueueFailures_;
            if (consecutiveQueueFailures_ >= queue_.size()) {
                queuePlaybackActive_ = false;
                notifyError(makeError(ErrorCode::PlaybackOpenFailed, "error.queue.all_items_failed",
                                      "all items in playback queue failed to open"));
            } else if (const auto nextIdx = queue_.next(); nextIdx.has_value()) {
                if (const auto* entry = queue_.currentEntry()) {
                    queueAction.openLocator = entry->item.locator();
                }
            }
        }
    } else if (const auto* eof = std::get_if<aurora::playback::events::EndOfFile>(&event)) {
        if (eof->reason == aurora::playback::EndOfFileReason::Natural && queuePlaybackActive_ &&
            !queue_.empty() && queue_.currentIndex().has_value()) {
            if (queue_.repeatMode() == aurora::domain::queue::RepeatMode::One) {
                if (engine_.capabilities().has(PlaybackCapability::Seek)) {
                    queueAction.restartInPlace = true;
                } else if (const auto* entry = queue_.currentEntry()) {
                    queueAction.openLocator = entry->item.locator();
                }
                return;
            }
            if (const auto nextIdx = queue_.next(); nextIdx.has_value()) {
                if (const auto* entry = queue_.currentEntry()) {
                    queueAction.openLocator = entry->item.locator();
                }
                return;
            }
        }
        const auto tr = PlaybackStateMachine::transition(state_, PlaybackEvent::EndReached);
        if (tr.isOk()) {
            state_ = tr.value().to;
            notifyState(state_);
        }
    }
}

void PlaybackService::notifyState(PlaybackState st) {
    const auto obsCopy = observers_;
    uiDispatcher_.post([obsCopy, st]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackStateChanged(st);
            }
        }
    });
}

void PlaybackService::notifyPosition(const PlaybackPosition& pos) {
    const auto obsCopy = observers_;
    uiDispatcher_.post([obsCopy, pos]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackPositionChanged(pos);
            }
        }
    });
}

void PlaybackService::notifyError(const Error& err) {
    const auto obsCopy = observers_;
    uiDispatcher_.post([obsCopy, err]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackError(err);
            }
        }
    });
}

void PlaybackService::notifyVolume(double volume01) {
    const auto obsCopy = observers_;
    uiDispatcher_.post([obsCopy, volume01]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackVolumeChanged(volume01);
            }
        }
    });
}

void PlaybackService::notifyMute(bool muted) {
    const auto obsCopy = observers_;
    uiDispatcher_.post([obsCopy, muted]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackMuteChanged(muted);
            }
        }
    });
}

void PlaybackService::notifySpeed(double speed) {
    const auto obsCopy = observers_;
    uiDispatcher_.post([obsCopy, speed]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackSpeedChanged(speed);
            }
        }
    });
}

void PlaybackService::notifyPitchCorrection(bool enabled) {
    const auto obsCopy = observers_;
    uiDispatcher_.post([obsCopy, enabled]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackPitchCorrectionChanged(enabled);
            }
        }
    });
}

void PlaybackService::notifyTracks(const std::vector<TrackInfo>& trackList) {
    const auto obsCopy = observers_;
    uiDispatcher_.post([obsCopy, trackList]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackTracksChanged(trackList);
            }
        }
    });
}

void PlaybackService::notifyChapters(const std::vector<ChapterInfo>& chapterList) {
    const auto obsCopy = observers_;
    uiDispatcher_.post([obsCopy, chapterList]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackChaptersChanged(chapterList);
            }
        }
    });
}

void PlaybackService::notifySelectedTracks() {
    const auto obsCopy = observers_;
    const auto aid = selectedAudioTrackId_;
    const auto sid = selectedSubtitleTrackId_;
    const auto vid = selectedVideoTrackId_;
    uiDispatcher_.post([obsCopy, aid, sid, vid]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackSelectedTracksChanged(aid, sid, vid);
            }
        }
    });
}

std::optional<std::int64_t> PlaybackService::selectedTrackId(TrackKind kind) const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    switch (kind) {
    case TrackKind::Audio:
        return selectedAudioTrackId_;
    case TrackKind::Subtitle:
        return selectedSubtitleTrackId_;
    case TrackKind::Video:
        return selectedVideoTrackId_;
    }
    return std::nullopt;
}

std::string PlaybackService::preferredAudioLanguage() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return preferredAudioLanguage_;
}

std::string PlaybackService::preferredSubtitleLanguage() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return preferredSubtitleLanguage_;
}

bool PlaybackService::recordHistoryEnabled() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return recordHistoryEnabled_;
}

std::string PlaybackService::subtitleFallbackCodepage() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return subtitleFallbackCodepage_;
}

bool PlaybackService::subtitleAutoDiscoveryEnabled() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return subtitleAutoDiscoveryEnabled_;
}

std::string PlaybackService::lastSubtitleWarningKey() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return lastSubtitleWarningKey_;
}

std::chrono::milliseconds PlaybackService::audioDelay() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return audioDelay_;
}

std::chrono::milliseconds PlaybackService::subDelay() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return subDelay_;
}

bool PlaybackService::isGaplessSupported() const noexcept {
    return engine_.capabilities().has(PlaybackCapability::Gapless);
}

aurora::domain::queue::PlaybackQueue& PlaybackService::queue() noexcept {
    return queue_;
}

const aurora::domain::queue::PlaybackQueue& PlaybackService::queue() const noexcept {
    return queue_;
}

void PlaybackService::notifyAudioDelay(std::int64_t delayMs) {
    const auto obsCopy = observers_;
    uiDispatcher_.post([obsCopy, delayMs]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackAudioDelayChanged(delayMs);
            }
        }
    });
}

void PlaybackService::notifySubDelay(std::int64_t delayMs) {
    const auto obsCopy = observers_;
    uiDispatcher_.post([obsCopy, delayMs]() {
        for (auto* obs : obsCopy) {
            if (obs != nullptr) {
                obs->onPlaybackSubDelayChanged(delayMs);
            }
        }
    });
}

void PlaybackService::persistDelayPreferenceIfAllowed(const std::string& itemKey, bool isAudio,
                                                      std::chrono::milliseconds delay) {
    if (settingsStore_ == nullptr || itemKey.empty()) {
        return;
    }
    const std::string key = "history.delay." + itemKey + (isAudio ? ".audioMs" : ".subMs");
    (void)settingsStore_->set(key, SettingValue{static_cast<std::int64_t>(delay.count())});
}

std::optional<std::chrono::milliseconds>
PlaybackService::loadPersistedDelayPreference(const std::string& itemKey, bool isAudio) const {
    if (settingsStore_ == nullptr || itemKey.empty()) {
        return std::nullopt;
    }
    const std::string key = "history.delay." + itemKey + (isAudio ? ".audioMs" : ".subMs");
    const auto res = settingsStore_->get(key);
    if (res.isErr() || !res.value().has_value()) {
        return std::nullopt;
    }
    if (const auto* msVal = std::get_if<std::int64_t>(&*res.value())) {
        if (*msVal >= kMinDelay.count() && *msVal <= kMaxDelay.count()) {
            return std::chrono::milliseconds{*msVal};
        }
    }
    return std::nullopt;
}

std::optional<std::int64_t> PlaybackService::resolveDefaultTrackLocked(TrackKind kind) const {
    const std::string& prefLang =
        (kind == TrackKind::Audio)
            ? preferredAudioLanguage_
            : (kind == TrackKind::Subtitle ? preferredSubtitleLanguage_ : std::string{});

    // Tier 1: User preferred language (if configured)
    if (!prefLang.empty()) {
        for (const auto& t : tracks_) {
            if (t.kind == kind && t.language.has_value() && *t.language == prefLang) {
                return t.id;
            }
        }
    }

    // Tier 2: Forced subtitle flag (subtitles only)
    if (kind == TrackKind::Subtitle) {
        for (const auto& t : tracks_) {
            if (t.kind == TrackKind::Subtitle && t.isForced) {
                return t.id;
            }
        }
    }

    // Tier 3: Container default flag
    for (const auto& t : tracks_) {
        if (t.kind == kind && t.isDefault) {
            return t.id;
        }
    }

    // Tier 4: First track for audio/video; Off (std::nullopt) for subtitles
    if (kind != TrackKind::Subtitle) {
        for (const auto& t : tracks_) {
            if (t.kind == kind) {
                return t.id;
            }
        }
    }
    return std::nullopt;
}

void PlaybackService::syncSelectedFlagsLocked() {
    for (auto& t : tracks_) {
        std::optional<std::int64_t> target;
        switch (t.kind) {
        case TrackKind::Audio:
            target = selectedAudioTrackId_;
            break;
        case TrackKind::Subtitle:
            target = selectedSubtitleTrackId_;
            break;
        case TrackKind::Video:
            target = selectedVideoTrackId_;
            break;
        }
        t.isSelected = target.has_value() && (t.id == *target);
    }
}

void PlaybackService::persistTrackPreferenceIfAllowed(const std::string& itemKey, TrackKind kind,
                                                      std::optional<std::int64_t> trackId) {
    if (settingsStore_ == nullptr || itemKey.empty()) {
        return;
    }
    const std::string key = "history.track." + itemKey + "." + trackKindKeySuffix(kind);
    if (trackId.has_value()) {
        (void)settingsStore_->set(key, SettingValue{*trackId});
    } else {
        (void)settingsStore_->set(key, SettingValue{std::int64_t{-1}});
    }
}

std::optional<std::int64_t>
PlaybackService::loadPersistedTrackPreference(const std::string& itemKey, TrackKind kind) const {
    if (settingsStore_ == nullptr || itemKey.empty()) {
        return std::nullopt;
    }
    const std::string key = "history.track." + itemKey + "." + trackKindKeySuffix(kind);
    const auto res = settingsStore_->get(key);
    if (res.isErr() || !res.value().has_value()) {
        return std::nullopt;
    }
    if (const auto* idVal = std::get_if<std::int64_t>(&*res.value())) {
        if (*idVal >= 0) {
            return *idVal;
        }
    }
    return std::nullopt;
}

double PlaybackService::volume() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return volume_;
}

double PlaybackService::volumePercent() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return volume_ * 100.0;
}

bool PlaybackService::isMuted() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return muted_;
}

double PlaybackService::speed() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return speed_;
}

bool PlaybackService::softBoostEnabled() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return softBoostEnabled_;
}

bool PlaybackService::clippingWarning() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return softBoostEnabled_ && volume_ > kMaxStandardVolume01;
}

bool PlaybackService::isPitchCorrectionSupported() const noexcept {
    return engine_.capabilities().has(PlaybackCapability::PitchCorrection);
}

bool PlaybackService::pitchCorrectionEnabled() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return pitchCorrectionEnabled_;
}

void PlaybackService::loadPersistedAudioSettings() {
    if (settingsStore_ == nullptr) {
        return;
    }

    bool softBoost = false;
    if (const auto r = settingsStore_->get("playback.softBoostEnabled");
        r.isOk() && r.value().has_value()) {
        if (const auto* b = std::get_if<bool>(&*r.value())) {
            softBoost = *b;
        }
    }

    double vol = 1.0;
    const double maxCeil = softBoost ? kMaxSoftBoostVolume01 : kMaxStandardVolume01;
    if (const auto r = settingsStore_->get("playback.defaultVolume");
        r.isOk() && r.value().has_value()) {
        if (const auto* d = std::get_if<double>(&*r.value())) {
            if (std::isfinite(*d) && *d >= kMinVolume01 && *d <= maxCeil) {
                vol = *d;
            }
        }
    }

    bool muted = false;
    if (const auto r = settingsStore_->get("playback.muted"); r.isOk() && r.value().has_value()) {
        if (const auto* b = std::get_if<bool>(&*r.value())) {
            muted = *b;
        }
    }

    double spd = 1.0;
    if (const auto r = settingsStore_->get("playback.defaultSpeed");
        r.isOk() && r.value().has_value()) {
        if (const auto* d = std::get_if<double>(&*r.value())) {
            if (std::isfinite(*d) && *d >= kMinSpeed && *d <= kMaxSpeed) {
                spd = *d;
            }
        }
    }

    bool pitch = isPitchCorrectionSupported();
    if (const auto r = settingsStore_->get("playback.pitchCorrectionEnabled");
        r.isOk() && r.value().has_value()) {
        if (const auto* b = std::get_if<bool>(&*r.value())) {
            pitch = isPitchCorrectionSupported() ? *b : false;
        }
    }

    bool recordHist = false;
    if (const auto r = settingsStore_->get("privacy.recordHistory");
        r.isOk() && r.value().has_value()) {
        if (const auto* b = std::get_if<bool>(&*r.value())) {
            recordHist = *b;
        }
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        softBoostEnabled_ = softBoost;
        volume_ = vol;
        muted_ = muted;
        speed_ = spd;
        pitchCorrectionEnabled_ = pitch;
        recordHistoryEnabled_ = recordHist;
        settingsDirty_ = false;
    }

    {
        EngineCallScope scope(mutex_, inEngineCall_, engineCallThread_);
        (void)engine_.setVolume(vol);
        (void)engine_.setMute(muted);
        (void)engine_.setSpeed(spd);
        if (isPitchCorrectionSupported()) {
            (void)engine_.setProperty("audio-pitch-correction",
                                      aurora::playback::PropertyValue{pitch});
        }
    }
}

void PlaybackService::persistAudioSettingsIfDue(bool force) {
    if (settingsStore_ == nullptr) {
        return;
    }

    double vol = 1.0;
    bool muted = false;
    double spd = 1.0;
    bool softBoost = false;
    bool pitch = true;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!settingsDirty_) {
            return;
        }
        const std::int64_t nowMs = clock_ != nullptr ? clock_->steadyNowMs() : 0;
        if (!force && clock_ != nullptr && (nowMs - lastSettingsSaveMs_) < settingsThrottleMs_) {
            return;
        }
        vol = volume_;
        muted = muted_;
        spd = speed_;
        softBoost = softBoostEnabled_;
        pitch = pitchCorrectionEnabled_;
        settingsDirty_ = false;
        lastSettingsSaveMs_ = nowMs;
    }

    (void)settingsStore_->set("playback.defaultVolume", SettingValue{vol});
    (void)settingsStore_->set("playback.muted", SettingValue{muted});
    (void)settingsStore_->set("playback.defaultSpeed", SettingValue{spd});
    (void)settingsStore_->set("playback.softBoostEnabled", SettingValue{softBoost});
    (void)settingsStore_->set("playback.pitchCorrectionEnabled", SettingValue{pitch});
}

} // namespace aurora::app::playback
