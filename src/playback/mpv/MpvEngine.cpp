#include "aurora/playback/mpv/MpvEngine.hpp"

#include "MpvError.hpp"
#include "MpvEventPump.hpp"
#include "MpvHandle.hpp"
#include "MpvPropertyTable.hpp"
#include "MpvVideoRenderer.hpp"
#include "aurora/domain/logging/LogSinks.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <iostream>
#include <mpv/client.h>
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

    bool observeProperty(std::uint64_t replyUserdata, std::string_view name,
                         MpvPropertyFormat fmt) override {
        if (handle_ == nullptr) {
            return false;
        }
        const std::string propName(name);
        return mpv_observe_property(handle_, replyUserdata, propName.c_str(), toMpvFormat(fmt)) >=
               0;
    }

    void unobserveByUserdata(std::uint64_t replyUserdata) override {
        if (handle_ != nullptr) {
            (void)mpv_unobserve_property(handle_, replyUserdata);
        }
    }

  private:
    mpv_handle* handle_;
};

std::optional<PropertyValue> mpvNodeToPropertyValue(const mpv_node& node) {
    switch (node.format) {
    case MPV_FORMAT_FLAG:
        return PropertyValue{node.u.flag != 0};
    case MPV_FORMAT_INT64:
        return PropertyValue{static_cast<std::int64_t>(node.u.int64)};
    case MPV_FORMAT_DOUBLE:
        return PropertyValue{node.u.double_};
    case MPV_FORMAT_STRING:
        return PropertyValue{std::string(node.u.string != nullptr ? node.u.string : "")};
    default:
        return std::nullopt;
    }
}

std::vector<MpvNodeTrack> extractTrackListNodes(const mpv_node* root) {
    std::vector<MpvNodeTrack> out;
    if (root == nullptr || root->format != MPV_FORMAT_NODE_ARRAY || root->u.list == nullptr) {
        return out;
    }
    const mpv_node_list* arr = root->u.list;
    const std::size_t count = static_cast<std::size_t>(std::max(0, arr->num));
    out.reserve(std::min(count, kMaxTrackListEntries));
    for (std::size_t i = 0; i < count && out.size() < kMaxTrackListEntries; ++i) {
        const mpv_node& item = arr->values[i];
        if (item.format != MPV_FORMAT_NODE_MAP || item.u.list == nullptr) {
            continue;
        }
        const mpv_node_list* map = item.u.list;
        MpvNodeTrack track{};
        for (int k = 0; k < map->num; ++k) {
            if (map->keys == nullptr || map->keys[k] == nullptr) {
                continue;
            }
            const std::string_view key(map->keys[k]);
            const mpv_node& val = map->values[k];
            if (key == "id" && val.format == MPV_FORMAT_INT64) {
                track.id = static_cast<std::int64_t>(val.u.int64);
            } else if (key == "type" && val.format == MPV_FORMAT_STRING &&
                       val.u.string != nullptr) {
                track.type = std::string(val.u.string);
            } else if (key == "lang" && val.format == MPV_FORMAT_STRING &&
                       val.u.string != nullptr) {
                track.lang = std::string(val.u.string);
            } else if (key == "title" && val.format == MPV_FORMAT_STRING &&
                       val.u.string != nullptr) {
                track.title = std::string(val.u.string);
            } else if (key == "codec" && val.format == MPV_FORMAT_STRING &&
                       val.u.string != nullptr) {
                track.codec = std::string(val.u.string);
            } else if (key == "default" && val.format == MPV_FORMAT_FLAG) {
                track.isDefault = (val.u.flag != 0);
            } else if (key == "forced" && val.format == MPV_FORMAT_FLAG) {
                track.isForced = (val.u.flag != 0);
            } else if (key == "external" && val.format == MPV_FORMAT_FLAG) {
                track.isExternal = (val.u.flag != 0);
            } else if (key == "selected" && val.format == MPV_FORMAT_FLAG) {
                track.isSelected = (val.u.flag != 0);
            }
        }
        out.push_back(std::move(track));
    }
    return out;
}

std::vector<MpvNodeChapter> extractChapterListNodes(const mpv_node* root) {
    std::vector<MpvNodeChapter> out;
    if (root == nullptr || root->format != MPV_FORMAT_NODE_ARRAY || root->u.list == nullptr) {
        return out;
    }
    const mpv_node_list* arr = root->u.list;
    const std::size_t count = static_cast<std::size_t>(std::max(0, arr->num));
    out.reserve(std::min(count, kMaxChapterListEntries));
    for (std::size_t i = 0; i < count && out.size() < kMaxChapterListEntries; ++i) {
        const mpv_node& item = arr->values[i];
        if (item.format != MPV_FORMAT_NODE_MAP || item.u.list == nullptr) {
            continue;
        }
        const mpv_node_list* map = item.u.list;
        MpvNodeChapter ch{};
        for (int k = 0; k < map->num; ++k) {
            if (map->keys == nullptr || map->keys[k] == nullptr) {
                continue;
            }
            const std::string_view key(map->keys[k]);
            const mpv_node& val = map->values[k];
            if (key == "title" && val.format == MPV_FORMAT_STRING && val.u.string != nullptr) {
                ch.title = std::string(val.u.string);
            } else if (key == "time" && val.format == MPV_FORMAT_DOUBLE) {
                ch.timeSec = val.u.double_;
            } else if (key == "time" && val.format == MPV_FORMAT_INT64) {
                ch.timeSec = static_cast<double>(val.u.int64);
            }
        }
        out.push_back(std::move(ch));
    }
    return out;
}

} // namespace

struct MpvEngine::Impl {
    explicit Impl(MpvEngineConfig cfg) : config(std::move(cfg)) {
        MpvHandle candidate(mpv_create());
        if (!candidate) {
            initError = makeError(ErrorCode::PlaybackInitFailed, "error.playback.init_failed",
                                  "mpv_create() returned null");
            return;
        }

        // Explicitly disable user config, user scripts, ytdl, and terminal input
        // per Slice 031 security/isolation requirements.
        const auto setOpt = [&](const char* k, const char* v, bool allowNotFound = false) -> bool {
            const int rc = mpv_set_option_string(candidate.get(), k, v);
            if (rc < 0) {
                if (allowNotFound && rc == MPV_ERROR_OPTION_NOT_FOUND) {
                    return true;
                }
                initError = translateMpvError(rc, std::string("setOpt(") + k + "=" + v +
                                                      "): " + mpv_error_string(rc));
                return false;
            }
            return true;
        };

        // Note: "ytdl" only exists when libmpv is built with Lua (#if HAVE_LUA);
        // "load-scripts=no" already disables all scripts when Lua is absent.
        if (!setOpt("config", "no") || !setOpt("load-scripts", "no") ||
            !setOpt("ytdl", "no", true) || !setOpt("terminal", "no") ||
            !setOpt("input-terminal", "no") || !setOpt("idle", "yes") ||
            !setOpt("vo", config.vo.c_str())) {
            return;
        }
        // Only pass explicit audio output drivers; empty or "auto" lets libmpv probe the
        // platform's native audio backend (WASAPI/Pulse/PipeWire/CoreAudio). Passing "auto"
        // literally fails on mpv 0.42 ("Audio output auto not found!").
        if (!config.ao.empty() && config.ao != "auto" && !setOpt("ao", config.ao.c_str())) {
            return;
        }

        (void)mpv_request_log_messages(candidate.get(), "warn");
        const int initRc = mpv_initialize(candidate.get());
        if (initRc < 0) {
            std::string detail = std::string("mpv_initialize: ") + mpv_error_string(initRc);
            while (const mpv_event* ev = mpv_wait_event(candidate.get(), 0.0)) {
                if (ev->event_id == MPV_EVENT_NONE) {
                    break;
                }
                if (ev->event_id == MPV_EVENT_LOG_MESSAGE && ev->data != nullptr) {
                    const auto* msg = static_cast<const mpv_event_log_message*>(ev->data);
                    if (msg->text != nullptr) {
                        detail += " | ";
                        detail += msg->text;
                    }
                }
            }
            initError = translateMpvError(initRc, detail);
            return;
        }

        handle = std::move(candidate);
        initialized = true;

        // Render context can only be created AFTER mpv_initialize() succeeds.
        if (config.vo == "libmpv") {
            videoRenderer = std::make_unique<MpvVideoRenderer>(handle.get());
        }

        propBackend = std::make_unique<LibMpvPropertyBackend>(handle.get());
        derivedCapabilities = observationSession.begin(*propBackend, propLogger);

        mpv_handle* rawHandle = handle.get();
        eventPump = std::make_unique<MpvEventPump>(
            [this, rawHandle]() -> RawMpvEvent {
                const mpv_event* ev = mpv_wait_event(rawHandle, 0.0);
                if (ev == nullptr || ev->event_id == MPV_EVENT_NONE) {
                    return RawMpvEvent{RawEventKind::None, 0, 0.0};
                }
                if (ev->event_id == MPV_EVENT_SHUTDOWN) {
                    return RawMpvEvent{RawEventKind::Shutdown, 0, 0.0};
                }

                RawMpvEvent raw{RawEventKind::OtherState, 0, 0.0, MpvEventSnapshot{}};
                MpvEventSnapshot& snap = *raw.snapshot;

                switch (ev->event_id) {
                case MPV_EVENT_START_FILE:
                    snap.type = MpvRawEventType::StartFile;
                    break;
                case MPV_EVENT_FILE_LOADED:
                    snap.type = MpvRawEventType::FileLoaded;
                    break;
                case MPV_EVENT_PLAYBACK_RESTART:
                    snap.type = MpvRawEventType::PlaybackRestart;
                    break;
                case MPV_EVENT_LOG_MESSAGE: {
                    const auto* msg = static_cast<const mpv_event_log_message*>(ev->data);
                    if (msg != nullptr && msg->text != nullptr) {
                        std::string line;
                        if (msg->prefix != nullptr) {
                            line += msg->prefix;
                            line += ": ";
                        }
                        line += msg->text;
                        while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
                            line.pop_back();
                        }
                        if (!line.empty()) {
                            std::lock_guard<std::mutex> diagLock(rawDiagMutex);
                            lastMpvLogLine = std::move(line);
                        }
                    }
                    break;
                }
                case MPV_EVENT_END_FILE: {
                    raw.kind = RawEventKind::EndFile;
                    snap.type = MpvRawEventType::EndFile;
                    const auto* ef = static_cast<const mpv_event_end_file*>(ev->data);
                    if (ef != nullptr) {
                        snap.mpvErrorCode = ef->error;
                        switch (ef->reason) {
                        case MPV_END_FILE_REASON_EOF:
                            snap.endFileReason = MpvEndFileReason::Eof;
                            break;
                        case MPV_END_FILE_REASON_STOP:
                            snap.endFileReason = MpvEndFileReason::Stop;
                            break;
                        case MPV_END_FILE_REASON_QUIT:
                            snap.endFileReason = MpvEndFileReason::Quit;
                            break;
                        case MPV_END_FILE_REASON_ERROR: {
                            snap.endFileReason = MpvEndFileReason::Error;
                            snap.endFileErrorKind = MpvEndFileErrorKind::Generic;
                            const char* errText = mpv_error_string(ef->error);
                            std::string rawDetail =
                                (errText != nullptr) ? std::string(errText) : std::string();
                            {
                                std::lock_guard<std::mutex> diagLock(rawDiagMutex);
                                if (!lastMpvLogLine.empty()) {
                                    if (!rawDetail.empty()) {
                                        rawDetail += " | ";
                                    }
                                    rawDetail += lastMpvLogLine;
                                }
                                lastRawError = rawDetail;
                            }
                            snap.errorDetail = std::move(rawDetail);
                            break;
                        }
                        case MPV_END_FILE_REASON_REDIRECT:
                            snap.endFileReason = MpvEndFileReason::Redirect;
                            break;
                        default:
                            snap.endFileReason = MpvEndFileReason::Unknown;
                            break;
                        }
                    }
                    break;
                }
                case MPV_EVENT_PROPERTY_CHANGE: {
                    snap.type = MpvRawEventType::PropertyChange;
                    const auto* prop = static_cast<const mpv_event_property*>(ev->data);
                    if (prop != nullptr && prop->name != nullptr) {
                        snap.propertyName = prop->name;
                        if (snap.propertyName == "time-pos") {
                            raw.kind = RawEventKind::PropertyTimePos;
                        }
                        if (prop->data != nullptr) {
                            if (prop->format == MPV_FORMAT_DOUBLE) {
                                const double d = *static_cast<const double*>(prop->data);
                                raw.timePosSec = d;
                                snap.propertyValue = PropertyValue{d};
                            } else if (prop->format == MPV_FORMAT_FLAG) {
                                const int f = *static_cast<const int*>(prop->data);
                                snap.propertyValue = PropertyValue{f != 0};
                            } else if (prop->format == MPV_FORMAT_INT64) {
                                const auto v = *static_cast<const std::int64_t*>(prop->data);
                                snap.propertyValue = PropertyValue{v};
                            } else if (prop->format == MPV_FORMAT_STRING) {
                                const char* s = *static_cast<const char* const*>(prop->data);
                                if (s != nullptr) {
                                    snap.propertyValue = PropertyValue{std::string(s)};
                                }
                            } else if (prop->format == MPV_FORMAT_NODE &&
                                       snap.propertyName == "track-list") {
                                domain::logging::NullLogger nodeLogger;
                                const auto rawNodes =
                                    extractTrackListNodes(static_cast<const mpv_node*>(prop->data));
                                snap.tracks = parseTrackListNodes(rawNodes, nodeLogger);
                            } else if (prop->format == MPV_FORMAT_NODE &&
                                       snap.propertyName == "chapter-list") {
                                domain::logging::NullLogger nodeLogger;
                                const auto rawNodes = extractChapterListNodes(
                                    static_cast<const mpv_node*>(prop->data));
                                snap.chapters = parseChapterListNodes(rawNodes, nodeLogger);
                            }
                        }
                    }
                    break;
                }
                default:
                    snap.type = MpvRawEventType::Unknown;
                    break;
                }
                return raw;
            },
            [this](const RawMpvEvent& raw) {
                if (!raw.snapshot.has_value()) {
                    return;
                }
                std::vector<std::function<void()>> externalTasks;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    if (shutDown) {
                        return;
                    }
                    const MpvMapperContext ctx{
                        .currentState = state,
                        .knownDuration = knownDuration,
                    };
                    auto domainEvents = mapMpvEvent(*raw.snapshot, ctx, propLogger);
                    for (auto& ev : domainEvents) {
                        if (auto* sc = std::get_if<events::StateChanged>(&ev)) {
                            if (sc->current == PlaybackState::Playing && startPausedPending) {
                                sc->current = PlaybackState::Paused;
                            }
                            state = sc->current;
                        } else if (const auto* dc = std::get_if<events::DurationChanged>(&ev)) {
                            knownDuration = dc->duration;
                        } else if (std::holds_alternative<events::EndOfFile>(ev)) {
                            state = PlaybackState::Ended;
                        } else if (std::holds_alternative<events::Error>(ev)) {
                            state = PlaybackState::Error;
                        }
                        emitLocked(ev, externalTasks);
                    }
                }
                stateCv.notify_all();
                for (auto& task : externalTasks) {
                    config.dispatchFn(std::move(task));
                }
            });
        mpv_set_wakeup_callback(
            rawHandle,
            [](void* ctx) {
                if (ctx != nullptr) {
                    static_cast<MpvEventPump*>(ctx)->notifyWakeup();
                }
            },
            eventPump.get());
    }

    Result<void> checkReadyLocked() const {
        if (shutDown) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.engine.shut_down",
                                               "MpvEngine called after shutdown"));
        }
        if (!initialized || !handle) {
            return Result<void>::err(initError.value_or(makeError(ErrorCode::PlaybackInitFailed,
                                                                  "error.playback.init_failed",
                                                                  "MpvEngine not initialized")));
        }
        return Result<void>::ok();
    }

    void transitionToLocked(PlaybackState next, std::vector<std::function<void()>>& externalTasks) {
        if (state == next) {
            return;
        }
        const auto prev = state;
        state = next;
        emitLocked(events::StateChanged{prev, next}, externalTasks);
        stateCv.notify_all();
    }

    void emitLocked(const EngineEvent& event, std::vector<std::function<void()>>& externalTasks) {
        if (!listenerState) {
            return;
        }
        auto st = listenerState;
        auto task = [st = std::move(st), event]() {
            std::vector<IEngineEventListener*> targets;
            {
                std::lock_guard<std::mutex> llock(st->mutex);
                if (!st->alive || st->listeners.empty()) {
                    return;
                }
                targets.reserve(st->listeners.size());
                for (const auto& entry : st->listeners) {
                    if (entry.second != nullptr) {
                        targets.push_back(entry.second);
                    }
                }
            }
            for (auto* listener : targets) {
                listener->onEngineEvent(event);
            }
        };
        if (config.dispatchFn) {
            externalTasks.push_back(std::move(task));
        } else {
            pendingDeliveries.push_back(std::move(task));
        }
    }

    struct ListenerState {
        std::mutex mutex{};
        bool alive{true};
        std::vector<std::pair<SubscriptionId, IEngineEventListener*>> listeners{};
    };

    MpvEngineConfig config;
    mutable std::mutex mutex{};
    mutable std::mutex rawDiagMutex{};
    std::string lastMpvLogLine{};
    std::string lastRawError{};
    std::condition_variable stateCv{};
    MpvHandle handle{};
    std::unique_ptr<MpvVideoRenderer> videoRenderer{};
    domain::logging::NullLogger propLogger{};
    std::unique_ptr<LibMpvPropertyBackend> propBackend{};
    MpvObservationSession observationSession{};
    PlaybackCapabilities derivedCapabilities{PlaybackCapabilities::none()};
    std::unique_ptr<MpvEventPump> eventPump{};
    bool initialized{false};
    bool shutDown{false};
    bool startPausedPending{false};
    std::optional<Error> initError{};
    PlaybackState state{PlaybackState::Idle};
    std::optional<std::chrono::milliseconds> knownDuration{};
    std::optional<MediaLocator> lastLocator{};
    SubscriptionId nextSubId{1};
    std::shared_ptr<ListenerState> listenerState{std::make_shared<ListenerState>()};
    std::deque<std::function<void()>> pendingDeliveries{};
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

std::optional<Error> MpvEngine::initError() const noexcept {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->initError;
}

Result<void> MpvEngine::load(const MediaLocator& locator, const LoadOptions& options) {
    std::vector<std::function<void()>> externalTasks;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
            return ready;
        }
        if (locator.isNetworkUrl() && !impl_->config.allowNetwork) {
            return Result<void>::err(makeError(ErrorCode::NetworkUnreachable,
                                               "error.network.disabled",
                                               "network playback disabled by default"));
        }

        impl_->startPausedPending = options.startPaused;
        impl_->knownDuration.reset();
        impl_->lastLocator = locator;
        const int pauseFlag = options.startPaused ? 1 : 0;
        (void)mpv_set_property(impl_->handle.get(), "pause", MPV_FORMAT_FLAG,
                               const_cast<int*>(&pauseFlag));
        // Reset per-file track selections to auto so stale explicit IDs (e.g. vid=1 from a
        // video-only file) do not interfere when loading an audio-only or different-layout file.
        (void)mpv_set_property_string(impl_->handle.get(), "vid", "auto");
        (void)mpv_set_property_string(impl_->handle.get(), "aid", "auto");
        (void)mpv_set_property_string(impl_->handle.get(), "sid", "auto");

        const std::string target(locator.rawString());
        const char* cmd[] = {"loadfile", target.c_str(), "replace", nullptr};
        const int rc = mpv_command(impl_->handle.get(), cmd);
        if (rc < 0) {
            impl_->transitionToLocked(PlaybackState::Error, externalTasks);
            for (auto& t : externalTasks) {
                impl_->config.dispatchFn(std::move(t));
            }
            return Result<void>::err(translateMpvError(rc, "loadfile"));
        }

        impl_->transitionToLocked(PlaybackState::Loading, externalTasks);
    }
    for (auto& t : externalTasks) {
        impl_->config.dispatchFn(std::move(t));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::play() {
    std::vector<std::function<void()>> externalTasks;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
            return ready;
        }
        if (impl_->state == PlaybackState::Idle || impl_->state == PlaybackState::Ended ||
            impl_->state == PlaybackState::Error) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.engine.invalid_state",
                                               "play() invalid in current state"));
        }
        impl_->startPausedPending = false;
        int flag = 0;
        const int rc = mpv_set_property(impl_->handle.get(), "pause", MPV_FORMAT_FLAG, &flag);
        if (rc < 0) {
            return Result<void>::err(translateMpvError(rc, "set pause=no"));
        }
        impl_->transitionToLocked(PlaybackState::Playing, externalTasks);
    }
    for (auto& t : externalTasks) {
        impl_->config.dispatchFn(std::move(t));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::pause() {
    std::vector<std::function<void()>> externalTasks;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
            return ready;
        }
        if (impl_->state == PlaybackState::Idle || impl_->state == PlaybackState::Ended ||
            impl_->state == PlaybackState::Error) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.engine.invalid_state",
                                               "pause() invalid in current state"));
        }
        impl_->startPausedPending = true;
        int flag = 1;
        const int rc = mpv_set_property(impl_->handle.get(), "pause", MPV_FORMAT_FLAG, &flag);
        if (rc < 0) {
            return Result<void>::err(translateMpvError(rc, "set pause=yes"));
        }
        impl_->transitionToLocked(PlaybackState::Paused, externalTasks);
    }
    for (auto& t : externalTasks) {
        impl_->config.dispatchFn(std::move(t));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::stop() {
    std::vector<std::function<void()>> externalTasks;
    {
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
        impl_->transitionToLocked(PlaybackState::Idle, externalTasks);
    }
    for (auto& t : externalTasks) {
        impl_->config.dispatchFn(std::move(t));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::seek(const SeekRequest& request) {
    std::vector<std::function<void()>> externalTasks;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
            return ready;
        }
        if (impl_->state != PlaybackState::Playing && impl_->state != PlaybackState::Paused &&
            impl_->state != PlaybackState::Buffering && impl_->state != PlaybackState::Ended) {
            return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                               "error.engine.invalid_state",
                                               "seek() invalid in current state"));
        }
        const bool wasEnded = (impl_->state == PlaybackState::Ended);
        if (wasEnded) {
            if (!impl_->lastLocator.has_value()) {
                return Result<void>::err(
                    makeError(ErrorCode::InternalInvalidState, "error.engine.invalid_state",
                              "seek() in Ended state has no previous media locator"));
            }
            impl_->startPausedPending = false;
            int flag = 0;
            (void)mpv_set_property(impl_->handle.get(), "pause", MPV_FORMAT_FLAG, &flag);

            const double baseSec =
                (request.mode == SeekMode::Relative && impl_->knownDuration.has_value())
                    ? static_cast<double>(impl_->knownDuration->count()) / 1000.0
                    : 0.0;
            const double offsetSec = static_cast<double>(request.offset.count()) / 1000.0;
            const double startSec = std::max(0.0, baseSec + offsetSec);
            const std::string target(impl_->lastLocator->rawString());
            const std::string startOpt = "start=" + std::to_string(startSec);
            // mpv 0.42 loadfile signature: loadfile <url> [<flags> [<index> [<options>]]]
            const char* cmd[] = {"loadfile", target.c_str(),   "replace",
                                 "-1",       startOpt.c_str(), nullptr};
            const int rc = mpv_command(impl_->handle.get(), cmd);
            if (rc < 0) {
                return Result<void>::err(translateMpvError(rc, "seek"));
            }
            impl_->transitionToLocked(PlaybackState::Loading, externalTasks);
        } else {
            const double sec = static_cast<double>(request.offset.count()) / 1000.0;
            const std::string secStr = std::to_string(sec);
            std::string flags = (request.mode == SeekMode::Absolute) ? "absolute" : "relative";
            flags += (request.precision == SeekPrecision::Exact) ? "+exact" : "+keyframes";
            const char* cmd[] = {"seek", secStr.c_str(), flags.c_str(), nullptr};
            const int rc = mpv_command(impl_->handle.get(), cmd);
            if (rc < 0) {
                return Result<void>::err(translateMpvError(rc, "seek"));
            }
        }
    }
    for (auto& t : externalTasks) {
        impl_->config.dispatchFn(std::move(t));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::setVolume(double volume01) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    if (!std::isfinite(volume01) || volume01 < 0.0) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.invalid_volume",
                                           "volume must be finite and >= 0"));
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
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.playback.invalid_speed",
                                           "speed must be in (0.0, 8.0]"));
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
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.engine.invalid_state",
                                           "selectTrack() invalid in current state"));
    }
    const char* prop = (kind == TrackKind::Video)   ? "vid"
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

Result<void> MpvEngine::frameStepForward() {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    if (!impl_->derivedCapabilities.has(domain::playback::PlaybackCapability::FrameStep)) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.playback.unsupported", "Frame step unsupported",
                                           false));
    }
    const char* cmd[] = {"frame-step", nullptr};
    const int rc = mpv_command(impl_->handle.get(), cmd);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "frame-step"));
    }
    return Result<void>::ok();
}

Result<void> MpvEngine::frameStepBackward() {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return ready;
    }
    if (!impl_->derivedCapabilities.has(domain::playback::PlaybackCapability::FrameStep)) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.playback.unsupported", "Frame step unsupported",
                                           false));
    }
    const char* cmd[] = {"frame-back-step", nullptr};
    const int rc = mpv_command(impl_->handle.get(), cmd);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "frame-back-step"));
    }
    return Result<void>::ok();
}

Result<PropertyValue> MpvEngine::getProperty(std::string_view name) const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (auto ready = impl_->checkReadyLocked(); ready.isErr()) {
        return Result<PropertyValue>::err(ready.error());
    }
    const std::string propName(name);
    mpv_node node{};
    const int rc = mpv_get_property(impl_->handle.get(), propName.c_str(), MPV_FORMAT_NODE, &node);
    if (rc < 0) {
        return Result<PropertyValue>::err(translateMpvError(rc, "getProperty"));
    }
    auto converted = mpvNodeToPropertyValue(node);
    mpv_free_node_contents(&node);
    if (converted.has_value()) {
        return Result<PropertyValue>::ok(std::move(*converted));
    }
    char* rawStr = nullptr;
    const int strRc =
        mpv_get_property(impl_->handle.get(), propName.c_str(), MPV_FORMAT_STRING, &rawStr);
    if (strRc < 0) {
        return Result<PropertyValue>::err(translateMpvError(strRc, "getProperty"));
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
    if (impl_->listenerState) {
        std::lock_guard<std::mutex> llock(impl_->listenerState->mutex);
        impl_->listenerState->listeners.emplace_back(id, listener);
    }
    return id;
}

void MpvEngine::unsubscribe(SubscriptionId id) {
    if (impl_->listenerState) {
        std::lock_guard<std::mutex> llock(impl_->listenerState->mutex);
        auto& ls = impl_->listenerState->listeners;
        ls.erase(std::remove_if(ls.begin(), ls.end(),
                                [id](const auto& pair) { return pair.first == id; }),
                 ls.end());
    }
}

void MpvEngine::pumpEvents() {
    std::deque<std::function<void()>> tasks;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        tasks.swap(impl_->pendingDeliveries);
    }
    for (auto& task : tasks) {
        if (task) {
            task();
        }
    }
}

bool MpvEngine::waitForState(PlaybackState target, std::chrono::milliseconds timeout) {
    {
        std::unique_lock<std::mutex> lock(impl_->mutex);
        const bool reached = impl_->stateCv.wait_for(lock, timeout, [&]() {
            return impl_->shutDown || impl_->state == target ||
                   impl_->state == PlaybackState::Error;
        });
        if (!reached) {
            return false;
        }
    }
    pumpEvents();
    return state() == target;
}

PlaybackState MpvEngine::state() const noexcept {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    return impl_->state;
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
        impl_->pendingDeliveries.clear();
        if (impl_->listenerState) {
            std::lock_guard<std::mutex> llock(impl_->listenerState->mutex);
            impl_->listenerState->alive = false;
            impl_->listenerState->listeners.clear();
        }
        if (impl_->handle && impl_->propBackend) {
            impl_->observationSession.end(*impl_->propBackend);
        }
        if (impl_->handle) {
            mpv_set_wakeup_callback(impl_->handle.get(), nullptr, nullptr);
        }
        pumpToStop = std::move(impl_->eventPump);
    }
    impl_->stateCv.notify_all();
    // Stop and join pump BEFORE destroying mpv_handle* to prevent handle-destruction races.
    if (pumpToStop) {
        pumpToStop->stop();
        pumpToStop.reset();
    }
    std::lock_guard<std::mutex> lock(impl_->mutex);
    // Lifecycle order: mpv_render_context_free() MUST have completed before
    // mpv_terminate_destroy().
    if (impl_->videoRenderer && impl_->videoRenderer->isInitialized()) {
        std::cerr
            << "ERROR [mpv.lifecycle]: MpvEngine::shutdown() called while render context "
               "is still initialized; releasing render context before mpv_terminate_destroy().\n";
        impl_->propLogger.log(
            domain::logging::LogLevel::Error, "mpv.lifecycle",
            "MpvEngine::shutdown() called while render context is still initialized");
        assert(false && "mpv_render_context must be freed before mpv_terminate_destroy()");
    }
    if (impl_->videoRenderer) {
        impl_->videoRenderer->setUpdateCallback({});
        impl_->videoRenderer->releaseOpenGL();
        (void)impl_->videoRenderer->resourceCounters().assertAllZero("MpvEngine::shutdown");
        impl_->videoRenderer->detachHandle();
    }
    impl_->handle.reset();
}

IVideoRenderer* MpvEngine::videoRenderer() noexcept {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->shutDown) {
        return nullptr;
    }
    return impl_->videoRenderer.get();
}

std::string MpvEngine::lastRawMpvError() const {
    {
        std::lock_guard<std::mutex> diagLock(impl_->rawDiagMutex);
        if (!impl_->lastRawError.empty()) {
            return impl_->lastRawError;
        }
    }
    std::lock_guard<std::mutex> lock(impl_->mutex);
    if (impl_->initError.has_value()) {
        return impl_->initError->diagnosticDetail;
    }
    return {};
}

} // namespace aurora::playback::mpv
