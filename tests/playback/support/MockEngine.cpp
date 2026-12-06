#include "MockEngine.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace aurora::tests::playback {

using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::playback;

MockEngine::MockEngine(FakeClock* clock, aurora::app::concurrency::IDispatcher* dispatcher)
    : clock_(clock != nullptr ? clock : &ownedClock_),
      dispatcher_(dispatcher != nullptr ? dispatcher : &ownedDispatcher_) {
    properties_.emplace("pause", false);
    properties_.emplace("volume", 100.0);
    tracks_ = {
        TrackInfo{.id = 1,
                  .kind = TrackKind::Video,
                  .title = "Video 1",
                  .codec = "h264",
                  .isDefault = true,
                  .isSelected = true},
        TrackInfo{.id = 2,
                  .kind = TrackKind::Audio,
                  .language = "eng",
                  .title = "Audio 1",
                  .codec = "aac",
                  .isDefault = true,
                  .isSelected = true},
    };
}

MockEngine::~MockEngine() {
    if (listenerState_) {
        std::lock_guard<std::mutex> lock(listenerState_->mutex);
        listenerState_->alive = false;
        listenerState_->listeners.clear();
    }
}

void MockEngine::pumpEvents() {
    if (dispatcher_ == &ownedDispatcher_) {
        ownedDispatcher_.pumpAll();
    }
}

PlaybackCapabilities MockEngine::capabilities() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return capabilities_;
}

void MockEngine::setCapabilities(PlaybackCapabilities caps) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    capabilities_ = caps;
}

Result<void> MockEngine::postShutdownError() const {
    return Result<void>::err(makeError(ErrorCode::InternalInvalidState, "error.engine.shut_down",
                                       "MockEngine command called after shutdown"));
}

Result<void> MockEngine::load(const MediaLocator& locator, const LoadOptions& options) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }

    if (pendingLoadFailure_.has_value()) {
        auto err = std::move(*pendingLoadFailure_);
        pendingLoadFailure_.reset();
        transitionTo(PlaybackState::Error);
        emit(events::Error{PlaybackError{.error = std::move(err), .locatorKind = locator.kind()}});
        return Result<void>::err(makeError(ErrorCode::PlaybackOpenFailed,
                                           "error.playback.open_failed", "injected load failure"));
    }

    currentLocator_ = locator;
    position_ = options.startPosition.value_or(std::chrono::milliseconds{0});
    startPausedPending_ = options.startPaused;
    transitionTo(PlaybackState::Loading);
    return Result<void>::ok();
}

void MockEngine::completeLoad() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_ || state_ != PlaybackState::Loading) {
        return;
    }
    emit(events::DurationChanged{scriptedDuration_});
    emit(events::TracksChanged{tracks_});
    emit(events::PositionChanged{PlaybackPosition::create(position_, scriptedDuration_)});
    transitionTo(startPausedPending_ ? PlaybackState::Paused : PlaybackState::Playing);
}

Result<void> MockEngine::play() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    switch (state_) {
    case PlaybackState::Loading:
    case PlaybackState::Buffering:
        startPausedPending_ = false;
        return Result<void>::ok();
    case PlaybackState::Playing:
        return Result<void>::ok();
    case PlaybackState::Paused:
        transitionTo(PlaybackState::Playing);
        return Result<void>::ok();
    case PlaybackState::Idle:
    case PlaybackState::Ended:
    case PlaybackState::Error:
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.engine.invalid_state",
                                           "play() invalid in current state"));
    }
    return Result<void>::ok();
}

Result<void> MockEngine::pause() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    switch (state_) {
    case PlaybackState::Loading:
        startPausedPending_ = true;
        return Result<void>::ok();
    case PlaybackState::Playing:
    case PlaybackState::Buffering:
        transitionTo(PlaybackState::Paused);
        return Result<void>::ok();
    case PlaybackState::Paused:
        return Result<void>::ok();
    case PlaybackState::Idle:
    case PlaybackState::Ended:
    case PlaybackState::Error:
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.engine.invalid_state",
                                           "pause() invalid in current state"));
    }
    return Result<void>::ok();
}

Result<void> MockEngine::stop() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    if (state_ == PlaybackState::Idle) {
        return Result<void>::ok();
    }
    position_ = std::chrono::milliseconds{0};
    currentLocator_.reset();
    transitionTo(PlaybackState::Idle);
    return Result<void>::ok();
}

Result<void> MockEngine::seek(const SeekRequest& request) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    if (!capabilities_.has(PlaybackCapability::Seek)) {
        return Result<void>::err(makeError(ErrorCode::PlaybackSeekFailed,
                                           "error.playback.seek_unsupported",
                                           "seek capability disabled"));
    }
    if (state_ != PlaybackState::Playing && state_ != PlaybackState::Paused &&
        state_ != PlaybackState::Buffering && state_ != PlaybackState::Ended) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.engine.invalid_state",
                                           "seek() invalid in current state"));
    }

    auto target =
        (request.mode == SeekMode::Absolute) ? request.offset : (position_ + request.offset);
    if (target.count() < 0) {
        target = std::chrono::milliseconds{0};
    }
    if (scriptedDuration_.has_value() && target > *scriptedDuration_) {
        target = *scriptedDuration_;
    }
    position_ = target;
    emit(events::PositionChanged{PlaybackPosition::create(position_, scriptedDuration_)});
    if (state_ == PlaybackState::Ended) {
        transitionTo(PlaybackState::Playing);
    }
    return Result<void>::ok();
}

Result<void> MockEngine::setVolume(double volume01) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    if (!std::isfinite(volume01) || volume01 < 0.0) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.invalid_volume",
                                           "volume must be finite and >= 0"));
    }
    volume_ = std::clamp(volume01, 0.0, 1.5);
    ++setVolumeCount_;
    properties_["volume"] = volume_;
    emit(events::PropertyChanged{"volume", volume_});
    return Result<void>::ok();
}

Result<void> MockEngine::setMute(bool muted) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    muted_ = muted;
    ++setMuteCount_;
    properties_["mute"] = muted_;
    emit(events::PropertyChanged{"mute", muted_});
    return Result<void>::ok();
}

Result<void> MockEngine::setSpeed(double speed) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    if (!std::isfinite(speed) || speed <= 0.0 || speed > 8.0) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.invalid_speed",
                                           "speed must be in (0.0, 8.0]"));
    }
    speed_ = speed;
    ++setSpeedCount_;
    properties_["speed"] = speed_;
    emit(events::PropertyChanged{"speed", speed_});
    return Result<void>::ok();
}

Result<void> MockEngine::selectTrack(TrackKind kind, std::optional<std::int64_t> trackId) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    if (state_ != PlaybackState::Playing && state_ != PlaybackState::Paused &&
        state_ != PlaybackState::Buffering) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.engine.invalid_state",
                                           "selectTrack() invalid in current state"));
    }
    if (trackId.has_value()) {
        const bool found = std::any_of(tracks_.begin(), tracks_.end(), [&](const TrackInfo& t) {
            return t.kind == kind && t.id == *trackId;
        });
        if (!found) {
            return Result<void>::err(makeError(ErrorCode::PlaybackTrackNotFound,
                                               "error.playback.track_not_found",
                                               "requested track id not found"));
        }
    }
    for (auto& t : tracks_) {
        if (t.kind == kind) {
            t.isSelected = trackId.has_value() && (t.id == *trackId);
        }
    }
    emit(events::TracksChanged{tracks_});
    return Result<void>::ok();
}

Result<void> MockEngine::addExternalSubtitle(const MediaLocator& locator) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    ++addExternalSubtitleCount_;
    lastExternalSubtitlePath_ = std::string(locator.rawString());
    if (pendingAddSubtitleFailure_.has_value()) {
        auto err = std::move(*pendingAddSubtitleFailure_);
        pendingAddSubtitleFailure_.reset();
        return Result<void>::err(std::move(err));
    }
    if (state_ != PlaybackState::Playing && state_ != PlaybackState::Paused &&
        state_ != PlaybackState::Buffering) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.engine.invalid_state",
                                           "addExternalSubtitle() invalid in current state"));
    }
    const std::int64_t newId = static_cast<std::int64_t>(tracks_.size()) + 1;
    tracks_.push_back(TrackInfo{
        .id = newId,
        .kind = TrackKind::Subtitle,
        .title = "External Subtitle",
        .isExternal = true,
        .isSelected = true,
    });
    emit(events::TracksChanged{tracks_});
    return Result<void>::ok();
}

Result<void> MockEngine::setAudioDelay(std::chrono::milliseconds delay) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    audioDelay_ = delay;
    ++setAudioDelayCount_;
    const double sec = static_cast<double>(delay.count()) / 1000.0;
    properties_["audio-delay"] = sec;
    emit(events::PropertyChanged{"audio-delay", sec});
    return Result<void>::ok();
}

Result<void> MockEngine::setSubtitleDelay(std::chrono::milliseconds delay) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    subtitleDelay_ = delay;
    ++setSubDelayCount_;
    const double sec = static_cast<double>(delay.count()) / 1000.0;
    properties_["sub-delay"] = sec;
    emit(events::PropertyChanged{"sub-delay", sec});
    return Result<void>::ok();
}

Result<PropertyValue> MockEngine::getProperty(std::string_view name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return Result<PropertyValue>::err(postShutdownError().error());
    }
    const auto it = properties_.find(name);
    if (it == properties_.end()) {
        return Result<PropertyValue>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                    "error.playback.unknown_property",
                                                    "unknown engine property"));
    }
    return Result<PropertyValue>::ok(it->second);
}

Result<void> MockEngine::setProperty(std::string_view name, const PropertyValue& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return postShutdownError();
    }
    if (name.empty()) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.unknown_property",
                                           "property name cannot be empty"));
    }
    properties_.insert_or_assign(std::string(name), value);
    emit(events::PropertyChanged{std::string(name), value});
    return Result<void>::ok();
}

SubscriptionId MockEngine::subscribe(IEngineEventListener* listener) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (listener == nullptr) {
        return 0;
    }
    const SubscriptionId id = nextSubId_++;
    if (listenerState_) {
        std::lock_guard<std::mutex> llock(listenerState_->mutex);
        listenerState_->listeners.emplace_back(id, listener);
    }
    return id;
}

void MockEngine::unsubscribe(SubscriptionId id) {
    if (listenerState_) {
        std::lock_guard<std::mutex> llock(listenerState_->mutex);
        auto& ls = listenerState_->listeners;
        ls.erase(std::remove_if(ls.begin(), ls.end(),
                                [id](const auto& pair) { return pair.first == id; }),
                 ls.end());
    }
}

void MockEngine::shutdown() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return;
    }
    if (simulatedShutdownDuration_.count() > 0 && clock_ != nullptr) {
        clock_->advance(simulatedShutdownDuration_);
    }
    shutDown_ = true;
    state_ = PlaybackState::Idle;
    if (listenerState_) {
        std::lock_guard<std::mutex> llock(listenerState_->mutex);
        listenerState_->listeners.clear();
    }
}

void MockEngine::setScriptedDuration(std::optional<std::chrono::milliseconds> duration) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    scriptedDuration_ = duration;
}

void MockEngine::setScriptedTracks(std::vector<TrackInfo> tracks) {
    std::lock_guard<std::mutex> lock(mutex_);
    tracks_ = std::move(tracks);
}

void MockEngine::advancePlayback(std::chrono::milliseconds elapsed) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_ || state_ != PlaybackState::Playing || elapsed.count() <= 0) {
        return;
    }
    if (clock_ != nullptr) {
        clock_->advance(elapsed);
    }
    const auto scaled = std::chrono::milliseconds{
        static_cast<std::int64_t>(static_cast<double>(elapsed.count()) * speed_)};
    position_ += scaled;
    if (scriptedDuration_.has_value() && position_ >= *scriptedDuration_) {
        position_ = *scriptedDuration_;
        emit(events::PositionChanged{PlaybackPosition::create(position_, scriptedDuration_)});
        transitionTo(PlaybackState::Ended);
        emit(events::EndOfFile{EndOfFileReason::Natural});
    } else {
        emit(events::PositionChanged{PlaybackPosition::create(position_, scriptedDuration_)});
    }
}

void MockEngine::emitBuffering(bool buffering, std::optional<double> percentage) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return;
    }
    emit(events::BufferingChanged{buffering, percentage});
}

void MockEngine::emitEndOfFile(EndOfFileReason reason) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return;
    }
    transitionTo(PlaybackState::Ended);
    emit(events::EndOfFile{reason});
}

void MockEngine::injectLoadFailure(Error err) {
    std::lock_guard<std::mutex> lock(mutex_);
    pendingLoadFailure_ = std::move(err);
}

void MockEngine::injectMidPlayError(Error err) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return;
    }
    transitionTo(PlaybackState::Error);
    emit(events::Error{PlaybackError{
        .error = std::move(err),
        .locatorKind = currentLocator_ ? std::optional(currentLocator_->kind()) : std::nullopt,
    }});
}

void MockEngine::injectEventFlood(std::size_t count) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return;
    }
    for (std::size_t i = 0; i < count; ++i) {
        emit(events::PositionChanged{PlaybackPosition::create(position_, scriptedDuration_)});
    }
}

void MockEngine::injectOutOfOrderPositionEvent(std::chrono::milliseconds outOfOrderPos) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (shutDown_) {
        return;
    }
    emit(events::PositionChanged{PlaybackPosition::create(outOfOrderPos, scriptedDuration_)});
}

void MockEngine::setSimulatedShutdownDuration(std::chrono::milliseconds duration) noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    simulatedShutdownDuration_ = duration;
}

PlaybackState MockEngine::state() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return state_;
}

bool MockEngine::isShutDown() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return shutDown_;
}

std::size_t MockEngine::setVolumeCount() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return setVolumeCount_;
}

std::size_t MockEngine::setMuteCount() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return setMuteCount_;
}

std::size_t MockEngine::setSpeedCount() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return setSpeedCount_;
}

std::size_t MockEngine::setAudioDelayCount() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return setAudioDelayCount_;
}

std::size_t MockEngine::setSubDelayCount() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return setSubDelayCount_;
}

std::chrono::milliseconds MockEngine::currentAudioDelay() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return audioDelay_;
}

std::chrono::milliseconds MockEngine::currentSubtitleDelay() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return subtitleDelay_;
}

void MockEngine::simulateRecreationReset() noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    audioDelay_ = std::chrono::milliseconds{0};
    subtitleDelay_ = std::chrono::milliseconds{0};
}

std::size_t MockEngine::addExternalSubtitleCount() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return addExternalSubtitleCount_;
}

std::string MockEngine::lastExternalSubtitlePath() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return lastExternalSubtitlePath_;
}

void MockEngine::injectAddExternalSubtitleFailure(Error err) {
    std::lock_guard<std::mutex> lock(mutex_);
    pendingAddSubtitleFailure_ = std::move(err);
}

double MockEngine::currentVolume() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return volume_;
}

bool MockEngine::currentMuted() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return muted_;
}

double MockEngine::currentSpeed() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return speed_;
}

void MockEngine::transitionTo(PlaybackState next) {
    if (state_ == next) {
        return;
    }
    const auto prev = state_;
    state_ = next;
    emit(events::StateChanged{prev, next});
}

void MockEngine::emit(const EngineEvent& event) {
    if (!listenerState_ || dispatcher_ == nullptr) {
        return;
    }
    auto state = listenerState_;
    dispatcher_->post([state = std::move(state), event]() {
        std::vector<IEngineEventListener*> targets;
        {
            std::lock_guard<std::mutex> llock(state->mutex);
            if (!state->alive || state->listeners.empty()) {
                return;
            }
            targets.reserve(state->listeners.size());
            for (const auto& entry : state->listeners) {
                if (entry.second != nullptr) {
                    targets.push_back(entry.second);
                }
            }
        }
        for (auto* listener : targets) {
            listener->onEngineEvent(event);
        }
    });
}

} // namespace aurora::tests::playback
