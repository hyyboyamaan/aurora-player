#include "aurora/playback/mpv/MpvEngine.hpp"

#include "MpvError.hpp"
#include "MpvEventPump.hpp"
#include "MpvHandle.hpp"
#include "MpvPropertyTable.hpp"
#include "aurora/domain/logging/LogSinks.hpp"

#include <mpv/client.h>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace aurora::playback::mpv {

using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;

namespace {

mpv_format toMpvFormat(MpvPropertyFormat fmt) noexcept {
    switch (fmt) {
    case MpvPropertyFormat::Double:
        return MPV_FORMAT_DOUBLE;
    case MpvPropertyFormat::Flag:
        return MPV_FORMAT_FLAG;
    case MpvPropertyFormat::Int64:
        return MPV_FORMAT_INT64;
    case MpvPropertyFormat::String:
        return MPV_FORMAT_STRING;
    case MpvPropertyFormat::Node:
        return MPV_FORMAT_NODE;
    }
    return MPV_FORMAT_NONE;
}

class LibMpvPropertyBackend final : public IMpvPropertyBackend {
public:
    explicit LibMpvPropertyBackend(mpv_handle* h) noexcept : handle_(h) {}

    bool probeProperty(std::string_view name, MpvPropertyFormat fmt) override {
        if (handle_ == nullptr) {
            return false;
        }
        const std::string propName(name);
        const mpv_format mf = toMpvFormat(fmt);
        if (mf == MPV_FORMAT_STRING) {
            char* s = nullptr;
            const int rc = mpv_get_property(handle_, propName.c_str(), mf, &s);
            if (s != nullptr) {
                mpv_free(s);
            }
            return rc >= 0 || rc == MPV_ERROR_PROPERTY_UNAVAILABLE;
        }
        if (mf == MPV_FORMAT_NODE) {
            mpv_node node{};
            const int rc = mpv_get_property(handle_, propName.c_str(), mf, &node);
            if (rc >= 0) {
                mpv_free_node_contents(&node);
            }
            return rc >= 0 || rc == MPV_ERROR_PROPERTY_UNAVAILABLE;
        }
        double dummy = 0.0;
        const int rc = mpv_get_property(handle_, propName.c_str(), mf, &dummy);
        return rc >= 0 || rc == MPV_ERROR_PROPERTY_UNAVAILABLE;
    }

    bool observeProperty(
        std::uint64_t replyUserdata,
        std::string_view name,
        MpvPropertyFormat fmt
    ) override {
        if (handle_ == nullptr) {
            return false;
        }
        const std::string propName(name);
        return mpv_observe_property(handle_, replyUserdata, propName.c_str(), toMpvFormat(fmt)) >= 0;
    }

    void unobserveByUserdata(std::uint64_t replyUserdata) override {
        if (handle_ != nullptr) {
            (void)mpv_unobserve_property(handle_, replyUserdata);
        }
    }

private:
    mpv_handle* handle_;
};

} // namespace

struct MpvEngine::Impl {
    explicit Impl(MpvEngineConfig cfg) : config(std::move(cfg)) {
        MpvHandle candidate(mpv_create());
        if (!candidate) {
            initError = makeError(
                ErrorCode::PlaybackInitFailed,
                "error.playback.init_failed",
                "mpv_create() returned null"
            );
            return;
        }

        // Explicitly disable user config, user scripts, ytdl, and terminal input
        // per Slice 031 security/isolation requirements (verified against mpv 0.39.0).
        const auto setOpt = [&](const char* k, const char* v) -> bool {
            const int rc = mpv_set_option_string(candidate.get(), k, v);
            if (rc < 0) {
                initError = translateMpvError(rc, k);
                return false;
            }
            return true;
        };

        if (!setOpt("config", "no") ||
            !setOpt("load-scripts", "no") ||
            !setOpt("ytdl", "no") ||
            !setOpt("terminal", "no") ||
            !setOpt("input-terminal", "no") ||
            !setOpt("idle", "yes") ||
            !setOpt("vo", config.vo.c_str()) ||
            !setOpt("ao", config.ao.c_str())) {
            return;
        }

        const int initRc = mpv_initialize(candidate.get());
        if (initRc < 0) {
            initError = translateMpvError(initRc, "mpv_initialize");
            return;
        }

        handle = std::move(candidate);
        initialized = true;

        propBackend = std::make_unique<LibMpvPropertyBackend>(handle.get());
        derivedCapabilities = observationSession.begin(*propBackend, propLogger);

        mpv_handle* rawHandle = handle.get();
        eventPump = std::make_unique<MpvEventPump>(
            [rawHandle]() -> RawMpvEvent {
                const mpv_event* ev = mpv_wait_event(rawHandle, 0.0);
                if (ev == nullptr || ev->event_id == MPV_EVENT_NONE) {
                    return RawMpvEvent{RawEventKind::None, 0, 0.0};
                }
                if (ev->event_id == MPV_EVENT_SHUTDOWN) {
                    return RawMpvEvent{RawEventKind::Shutdown, 0, 0.0};
                }
                if (ev->event_id == MPV_EVENT_END_FILE) {
                    return RawMpvEvent{RawEventKind::EndFile, 0, 0.0};
                }
                if (ev->event_id == MPV_EVENT_PROPERTY_CHANGE) {
                    return RawMpvEvent{RawEventKind::PropertyTimePos, 0, 0.0};
                }
                return RawMpvEvent{RawEventKind::OtherState, 0, 0.0};
            },
            [](const RawMpvEvent&) {
                // Event-to-domain mapping is implemented in Slice 033.
            }
        );
        mpv_set_wakeup_callback(
            rawHandle,
            [](void* ctx) {
                if (ctx != nullptr) {
                    static_cast<MpvEventPump*>(ctx)->notifyWakeup();
                }
            },
            eventPump.get()
        );
    }

    Result<void> checkReadyLocked() const {
        if (shutDown) {
            return Result<void>::err(makeError(
                ErrorCode::InternalInvalidState,
                "error.engine.shut_down",
                "MpvEngine called after shutdown"
            ));
        }
        if (!initialized || !handle) {
            return Result<void>::err(
                initError.value_or(makeError(
                    ErrorCode::PlaybackInitFailed,
                    "error.playback.init_failed",
                    "MpvEngine not initialized"
                ))
            );
        }
        return Result<void>::ok();
    }

    void transitionTo(PlaybackState next) {
        if (state == next) {
            return;
        }
        const auto prev = state;
        state = next;
        emit(events::StateChanged{prev, next});
    }

    void emit(const EngineEvent& event) {
        for (const auto& [_, listener] : listeners) {
            if (listener != nullptr) {
                listener->onEngineEvent(event);
            }
        }
    }

    MpvEngineConfig config;
    mutable std::mutex mutex{};
    MpvHandle handle{};
    domain::logging::NullLogger propLogger{};
    std::unique_ptr<LibMpvPropertyBackend> propBackend{};
    MpvObservationSession observationSession{};
    PlaybackCapabilities derivedCapabilities{PlaybackCapabilities::none()};
    std::unique_ptr<MpvEventPump> eventPump{};
    bool initialized{false};
    bool shutDown{false};
    std::optional<Error> initError{};
    PlaybackState state{PlaybackState::Idle};
    SubscriptionId nextSubId{1};
    std::vector<std::pair<SubscriptionId, IEngineEventListener*>> listeners{};
};

MpvEngine::MpvEngine(MpvEngineConfig config) : impl_(std::make_unique<Impl>(std::move(config))) {}

MpvEngine::~MpvEngine() {
    shutdown();
}

PlaybackCapabilities MpvEngine::capabilities() const noexcept {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->derivedCapabilities;
}

bool MpvEngine::isInitialized() const noexcept {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->initialized && !impl_->shutDown;
}

Result<void> MpvEngine::load(const MediaLocator& locator, const LoadOptions& options) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    if (locator.isNetworkUrl() && !impl_->config.allowNetwork) {
        return Result<void>::err(makeError(
            ErrorCode::NetworkUnreachable,
            "error.network.disabled",
            "network playback disabled by default"
        ));
    }

    const int pauseFlag = options.startPaused ? 1 : 0;
    (void)mpv_set_property(impl_->handle.get(), "pause", MPV_FORMAT_FLAG, const_cast<int*>(&pauseFlag));

    const std::string target(locator.rawString());
    const char* cmd[] = {"loadfile", target.c_str(), "replace", nullptr};
    const int rc = mpv_command(impl_->handle.get(), cmd);
    if (rc < 0) {
        impl_->transitionTo(PlaybackState::Error);
        return Result<void>::err(translateMpvError(rc, "loadfile"));
    }

    impl_->transitionTo(PlaybackState::Loading);
    impl_->transitionTo(options.startPaused ? PlaybackState::Paused : PlaybackState::Playing);
    return Result<void>::ok();
}

Result<void> MpvEngine::play() {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    if (impl_->state == PlaybackState::Idle || impl_->state == PlaybackState::Ended ||
        impl_->state == PlaybackState::Error) {
        return Result<void>::err(makeError(
            ErrorCode::InternalInvalidState,
            "error.engine.invalid_state",
            "play() invalid in current state"
        ));
    }
    int flag = 0;
    const int rc = mpv_set_property(impl_->handle.get(), "pause", MPV_FORMAT_FLAG, &flag);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "set pause=no"));
    }
    impl_->transitionTo(PlaybackState::Playing);
    return Result<void>::ok();
}

Result<void> MpvEngine::pause() {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    if (impl_->state == PlaybackState::Idle || impl_->state == PlaybackState::Ended ||
        impl_->state == PlaybackState::Error) {
        return Result<void>::err(makeError(
            ErrorCode::InternalInvalidState,
            "error.engine.invalid_state",
            "pause() invalid in current state"
        ));
    }
    int flag = 1;
    const int rc = mpv_set_property(impl_->handle.get(), "pause", MPV_FORMAT_FLAG, &flag);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "set pause=yes"));
    }
    impl_->transitionTo(PlaybackState::Paused);
    return Result<void>::ok();
}

Result<void> MpvEngine::stop() {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    if (impl_->state == PlaybackState::Idle) {
        return Result<void>::ok();
    }
    const char* cmd[] = {"stop", nullptr};
    const int rc = mpv_command(impl_->handle.get(), cmd);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "stop"));
    }
    impl_->transitionTo(PlaybackState::Idle);
    return Result<void>::ok();
}

Result<void> MpvEngine::seek(const SeekRequest& request) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    if (impl_->state != PlaybackState::Playing && impl_->state != PlaybackState::Paused &&
        impl_->state != PlaybackState::Buffering) {
        return Result<void>::err(makeError(
            ErrorCode::InternalInvalidState,
            "error.engine.invalid_state",
            "seek() invalid in current state"
        ));
    }
    const double sec = static_cast<double>(request.offset.count()) / 1000.0;
    const std::string secStr = std::to_string(sec);
    std::string flags = (request.mode == SeekMode::Absolute) ? "absolute" : "relative";
    flags += (request.precision == SeekPrecision::Exact) ? "+exact" : "+keyframes";
    const char* cmd[] = {"seek", secStr.c_str(), flags.c_str(), nullptr};
    const int rc = mpv_command(impl_->handle.get(), cmd);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "seek"));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::setVolume(double volume01) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    if (!std::isfinite(volume01) || volume01 < 0.0) {
        return Result<void>::err(makeError(
            ErrorCode::ConfigurationInvalid,
            "error.playback.invalid_volume",
            "volume must be finite and >= 0"
        ));
    }
    double mpvVol = std::clamp(volume01, 0.0, 1.5) * 100.0;
    const int rc = mpv_set_property(impl_->handle.get(), "volume", MPV_FORMAT_DOUBLE, &mpvVol);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "set volume"));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::setMute(bool muted) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    int flag = muted ? 1 : 0;
    const int rc = mpv_set_property(impl_->handle.get(), "mute", MPV_FORMAT_FLAG, &flag);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "set mute"));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::setSpeed(double speed) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    if (!std::isfinite(speed) || speed <= 0.0 || speed > 8.0) {
        return Result<void>::err(makeError(
            ErrorCode::ConfigurationInvalid,
            "error.playback.invalid_speed",
            "speed must be in (0.0, 8.0]"
        ));
    }
    const int rc = mpv_set_property(impl_->handle.get(), "speed", MPV_FORMAT_DOUBLE, &speed);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "set speed"));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::selectTrack(TrackKind kind, std::optional<std::int64_t> trackId) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    if (impl_->state != PlaybackState::Playing && impl_->state != PlaybackState::Paused &&
        impl_->state != PlaybackState::Buffering) {
        return Result<void>::err(makeError(
            ErrorCode::InternalInvalidState,
            "error.engine.invalid_state",
            "selectTrack() invalid in current state"
        ));
    }
    const char* prop = (kind == TrackKind::Video) ? "vid"
                     : (kind == TrackKind::Audio) ? "aid"
                                                  : "sid";
    int rc = 0;
    if (trackId.has_value()) {
        std::int64_t id = *trackId;
        rc = mpv_set_property(impl_->handle.get(), prop, MPV_FORMAT_INT64, &id);
    } else {
        rc = mpv_set_property_string(impl_->handle.get(), prop, "no");
    }
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "selectTrack"));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::addExternalSubtitle(const MediaLocator& subtitleLocator) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    const std::string path(subtitleLocator.rawString());
    const char* cmd[] = {"sub-add", path.c_str(), "select", nullptr};
    const int rc = mpv_command(impl_->handle.get(), cmd);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "sub-add"));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::setAudioDelay(std::chrono::milliseconds delay) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    double sec = static_cast<double>(delay.count()) / 1000.0;
    const int rc = mpv_set_property(impl_->handle.get(), "audio-delay", MPV_FORMAT_DOUBLE, &sec);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "set audio-delay"));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::setSubtitleDelay(std::chrono::milliseconds delay) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    double sec = static_cast<double>(delay.count()) / 1000.0;
    const int rc = mpv_set_property(impl_->handle.get(), "sub-delay", MPV_FORMAT_DOUBLE, &sec);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "set sub-delay"));
    }
    return Result<void>::ok();
}

Result<PropertyValue> MpvEngine::getProperty(std::string_view name) const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return Result<PropertyValue>::err(ready.error());
    }
    const std::string propName(name);
    char* rawStr = nullptr;
    const int rc = mpv_get_property(impl_->handle.get(), propName.c_str(), MPV_FORMAT_STRING, &rawStr);
    if (rc < 0) {
        return Result<PropertyValue>::err(translateMpvError(rc, "getProperty"));
    }
    std::string out = rawStr != nullptr ? std::string(rawStr) : std::string{};
    if (rawStr != nullptr) {
        mpv_free(rawStr);
    }
    return Result<PropertyValue>::ok(PropertyValue{std::move(out)});
}

Result<void> MpvEngine::setProperty(std::string_view name, const PropertyValue& value) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    const std::string propName(name);
    int rc = 0;
    if (const auto* b = std::get_if<bool>(&value)) {
        int flag = *b ? 1 : 0;
        rc = mpv_set_property(impl_->handle.get(), propName.c_str(), MPV_FORMAT_FLAG, &flag);
    } else if (const auto* i = std::get_if<std::int64_t>(&value)) {
        std::int64_t v = *i;
        rc = mpv_set_property(impl_->handle.get(), propName.c_str(), MPV_FORMAT_INT64, &v);
    } else if (const auto* d = std::get_if<double>(&value)) {
        double v = *d;
        rc = mpv_set_property(impl_->handle.get(), propName.c_str(), MPV_FORMAT_DOUBLE, &v);
    } else if (const auto* s = std::get_if<std::string>(&value)) {
        rc = mpv_set_property_string(impl_->handle.get(), propName.c_str(), s->c_str());
    }
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "setProperty"));
    }
    return Result<void>::ok();
}

SubscriptionId MpvEngine::subscribe(IEngineEventListener* listener) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (listener == nullptr || impl_->shutDown) {
        return 0;
    }
    const SubscriptionId id = impl_->nextSubId++;
    impl_->listeners.emplace_back(id, listener);
    return id;
}

void MpvEngine::unsubscribe(SubscriptionId id) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->listeners.erase(
        std::remove_if(
            impl_->listeners.begin(),
            impl_->listeners.end(),
            [id](const auto& pair) { return pair.first == id; }
        ),
        impl_->listeners.end()
    );
}

void MpvEngine::shutdown() noexcept {
    std::unique_ptr<MpvEventPump> pumpToStop;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (impl_->shutDown) {
            return;
        }
        impl_->shutDown = true;
        impl_->initialized = false;
        impl_->state = PlaybackState::Idle;
        impl_->listeners.clear();
        if (impl_->handle && impl_->propBackend) {
            impl_->observationSession.end(*impl_->propBackend);
        }
        if (impl_->handle) {
            mpv_set_wakeup_callback(impl_->handle.get(), nullptr, nullptr);
        }
        pumpToStop = std::move(impl_->eventPump);
    }
    // Stop and join pump BEFORE destroying mpv_handle* to prevent handle-destruction races.
    if (pumpToStop) {
        pumpToStop->stop();
        pumpToStop.reset();
    }
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->handle.reset();
}

} // namespace aurora::playback::mpv
