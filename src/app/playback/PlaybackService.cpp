#include "aurora/app/playback/PlaybackService.hpp"

#include <algorithm>
#include <utility>

namespace aurora::app::playback {

using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;

PlaybackService::PlaybackService(
    aurora::playback::IPlaybackEngine& engine,
    concurrency::IDispatcher& uiDispatcher,
    storage::IFileSystem& fileSystem,
    ILogger& logger
)
    : engine_(engine),
      uiDispatcher_(uiDispatcher),
      fileSystem_(fileSystem),
      logger_(logger) {
    subId_ = engine_.subscribe(this);
}

PlaybackService::~PlaybackService() {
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
    if (request.locator.rawString().empty()) {
        const auto err = makeError(
            ErrorCode::ConfigurationInvalid,
            "error.media.invalid_locator",
            "empty media locator"
        );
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
        const auto err = makeError(
            ErrorCode::FileNotFound,
            "error.file.not_found",
            "local media file not found"
        );
        AURORA_LOG_WARN(
            logger_,
            "app.playback",
            "failed to open missing local media",
            makeField("path", Sensitive<std::string>(std::string(request.locator.rawString())))
        );
        notifyState(PlaybackState::Error);
        notifyError(err);
        if (onDone) {
            onDone(Result<void>::err(err));
        }
        return;
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        ++loadGeneration_;
        const auto tr = PlaybackStateMachine::transition(state_, PlaybackEvent::LoadRequested);
        if (tr.isErr()) {
            if (onDone) {
                onDone(Result<void>::err(tr.error()));
            }
            return;
        }
        state_ = tr.value().to;
        position_ = PlaybackPosition::create(
            request.startPosition.value_or(std::chrono::milliseconds{0}),
            std::nullopt
        );
    }
    notifyState(PlaybackState::Loading);

    const aurora::playback::LoadOptions opts{
        .startPosition = request.startPosition,
        .startPaused = request.startPaused,
        .hardwareDecode = true,
    };
    const auto loadRes = engine_.load(request.locator, opts);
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

    const auto res = engine_.play();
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

    const auto res = engine_.pause();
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
        const auto tr = PlaybackStateMachine::transition(state_, PlaybackEvent::StopRequested);
        if (tr.isErr()) {
            if (onDone) {
                onDone(Result<void>::err(tr.error()));
            }
            return;
        }
    }

    const auto res = engine_.stop();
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

void PlaybackService::seek(const PlaybackSeekTarget&, CompletionCallback onDone) {
    if (onDone) {
        onDone(Result<void>::err(makeError(ErrorCode::InternalNotImplemented, "error.not_implemented")));
    }
}

Result<void> PlaybackService::setVolume(double) {
    return Result<void>::err(makeError(ErrorCode::InternalNotImplemented, "error.not_implemented"));
}

Result<void> PlaybackService::setMute(bool) {
    return Result<void>::err(makeError(ErrorCode::InternalNotImplemented, "error.not_implemented"));
}

Result<void> PlaybackService::setSpeed(double) {
    return Result<void>::err(makeError(ErrorCode::InternalNotImplemented, "error.not_implemented"));
}

Result<void> PlaybackService::selectTrack(TrackKind, std::optional<std::int64_t>) {
    return Result<void>::err(makeError(ErrorCode::InternalNotImplemented, "error.not_implemented"));
}

void PlaybackService::addExternalSubtitle(const MediaLocator&, CompletionCallback onDone) {
    if (onDone) {
        onDone(Result<void>::err(makeError(ErrorCode::InternalNotImplemented, "error.not_implemented")));
    }
}

Result<std::uint64_t> PlaybackService::enqueue(MediaItem) {
    return Result<std::uint64_t>::err(
        makeError(ErrorCode::InternalNotImplemented, "error.not_implemented")
    );
}

Result<void> PlaybackService::removeFromQueue(std::size_t) {
    return Result<void>::err(makeError(ErrorCode::InternalNotImplemented, "error.not_implemented"));
}

void PlaybackService::next(CompletionCallback onDone) {
    if (onDone) {
        onDone(Result<void>::err(makeError(ErrorCode::InternalNotImplemented, "error.not_implemented")));
    }
}

void PlaybackService::previous(CompletionCallback onDone) {
    if (onDone) {
        onDone(Result<void>::err(makeError(ErrorCode::InternalNotImplemented, "error.not_implemented")));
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

std::uint64_t PlaybackService::currentLoadGeneration() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return loadGeneration_;
}

void PlaybackService::onEngineEvent(const aurora::playback::EngineEvent& event) {
    std::uint64_t gen = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        gen = loadGeneration_;
    }
    onEngineEventForGeneration(gen, event);
}

void PlaybackService::onEngineEventForGeneration(
    std::uint64_t generationId,
    const aurora::playback::EngineEvent& event
) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (generationId != loadGeneration_) {
        AURORA_LOG_DEBUG(
            logger_,
            "app.playback",
            "ignoring stale engine event from superseded load generation"
        );
        return;
    }
    handleEventLocked(event);
}

void PlaybackService::handleEventLocked(const aurora::playback::EngineEvent& event) {
    if (const auto* sc = std::get_if<aurora::playback::events::StateChanged>(&event)) {
        if (state_ != sc->current) {
            state_ = sc->current;
            notifyState(state_);
        }
    } else if (const auto* pc = std::get_if<aurora::playback::events::PositionChanged>(&event)) {
        position_ = pc->position;
        notifyPosition(position_);
    } else if (const auto* tc = std::get_if<aurora::playback::events::TracksChanged>(&event)) {
        tracks_ = tc->tracks;
    } else if (const auto* err = std::get_if<aurora::playback::events::Error>(&event)) {
        state_ = PlaybackState::Error;
        notifyState(state_);
        notifyError(err->error.error);
    } else if (std::holds_alternative<aurora::playback::events::EndOfFile>(event)) {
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

} // namespace aurora::app::playback
