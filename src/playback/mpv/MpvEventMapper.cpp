#include "MpvEventMapper.hpp"

#include "aurora/domain/errors/Redaction.hpp"

#include <cmath>
#include <utility>

namespace aurora::playback::mpv {

using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::playback;

namespace {

Error mapEndFileError(const MpvEventSnapshot& ev) {
    ErrorCode code = ErrorCode::PlaybackOpenFailed;
    std::string key = "error.playback.open_failed";
    bool retryable = false;

    switch (ev.endFileErrorKind) {
    case MpvEndFileErrorKind::UnsupportedFormat:
        code = ErrorCode::FileUnsupportedFormat;
        key = "error.file.unsupported_format";
        break;
    case MpvEndFileErrorKind::NotFound:
        code = ErrorCode::FileNotFound;
        key = "error.file.not_found";
        break;
    case MpvEndFileErrorKind::PermissionDenied:
        code = ErrorCode::FilePermissionDenied;
        key = "error.file.permission_denied";
        break;
    case MpvEndFileErrorKind::Network:
        code = ErrorCode::NetworkUnreachable;
        key = "error.network.unreachable";
        retryable = true;
        break;
    case MpvEndFileErrorKind::DecodeFailure:
        code = ErrorCode::PlaybackDecoderError;
        key = "error.playback.decode_failed";
        break;
    case MpvEndFileErrorKind::Generic:
    case MpvEndFileErrorKind::None:
        code = ErrorCode::PlaybackOpenFailed;
        key = "error.playback.open_failed";
        break;
    }

    const std::string detail = redactSensitiveText(ev.errorDetail);
    return makeError(code, std::move(key), detail, retryable);
}

std::optional<std::chrono::milliseconds> secondsToMs(const PropertyValue& val) noexcept {
    if (const auto* d = std::get_if<double>(&val)) {
        if (!std::isfinite(*d) || *d < 0.0) {
            return std::nullopt;
        }
        return std::chrono::milliseconds{static_cast<std::int64_t>(*d * 1000.0)};
    }
    if (const auto* i = std::get_if<std::int64_t>(&val)) {
        if (*i < 0) {
            return std::nullopt;
        }
        return std::chrono::milliseconds{*i * 1000};
    }
    return std::nullopt;
}

} // namespace

std::vector<EngineEvent> mapMpvEvent(const MpvEventSnapshot& ev, const MpvMapperContext& ctx,
                                     ILogger& logger) {
    std::vector<EngineEvent> out;

    switch (ev.type) {
    case MpvRawEventType::StartFile:
        out.emplace_back(events::StateChanged{ctx.currentState, PlaybackState::Loading});
        return out;

    case MpvRawEventType::FileLoaded:
        if (ctx.currentState != PlaybackState::Playing) {
            out.emplace_back(events::StateChanged{ctx.currentState, PlaybackState::Playing});
        }
        return out;

    case MpvRawEventType::PlaybackRestart:
        out.emplace_back(events::BufferingChanged{false, std::nullopt});
        if (ctx.currentState == PlaybackState::Buffering) {
            out.emplace_back(events::StateChanged{ctx.currentState, PlaybackState::Playing});
        }
        return out;

    case MpvRawEventType::EndFile:
        switch (ev.endFileReason) {
        case MpvEndFileReason::Eof:
            out.emplace_back(events::EndOfFile{EndOfFileReason::Natural});
            out.emplace_back(events::StateChanged{ctx.currentState, PlaybackState::Ended});
            return out;
        case MpvEndFileReason::Stop:
        case MpvEndFileReason::Quit:
            out.emplace_back(events::EndOfFile{EndOfFileReason::Stopped});
            out.emplace_back(events::StateChanged{ctx.currentState, PlaybackState::Idle});
            return out;
        case MpvEndFileReason::Redirect:
            out.emplace_back(events::EndOfFile{EndOfFileReason::Redirect});
            return out;
        case MpvEndFileReason::Error:
            out.emplace_back(events::EndOfFile{EndOfFileReason::Error});
            out.emplace_back(events::StateChanged{ctx.currentState, PlaybackState::Error});
            out.emplace_back(events::Error{PlaybackError{.error = mapEndFileError(ev)}});
            return out;
        case MpvEndFileReason::Unknown:
            AURORA_LOG_DEBUG(logger, "mpv.mapper", "ignoring end-file with unknown reason");
            return out;
        }
        return out;

    case MpvRawEventType::PropertyChange:
        if (ev.propertyName == "track-list" && ev.tracks.has_value()) {
            out.emplace_back(events::TracksChanged{*ev.tracks});
            return out;
        }
        if (ev.propertyName == "chapter-list" && ev.chapters.has_value()) {
            out.emplace_back(events::ChaptersChanged{
                normalizeChapters(*ev.chapters, ctx.knownDuration, logger)});
            return out;
        }
        if (ev.propertyName.empty() || !ev.propertyValue.has_value()) {
            AURORA_LOG_DEBUG(logger, "mpv.mapper", "ignoring malformed property-change event");
            return out;
        }
        if (ev.propertyName == "time-pos") {
            const auto posMs = secondsToMs(*ev.propertyValue);
            if (!posMs.has_value()) {
                AURORA_LOG_DEBUG(logger, "mpv.mapper", "ignoring invalid time-pos value");
                return out;
            }
            out.emplace_back(
                events::PositionChanged{PlaybackPosition::create(*posMs, ctx.knownDuration)});
            return out;
        }
        if (ev.propertyName == "duration") {
            out.emplace_back(events::DurationChanged{secondsToMs(*ev.propertyValue)});
            return out;
        }
        if (ev.propertyName == "pause") {
            if (const auto* paused = std::get_if<bool>(&*ev.propertyValue)) {
                const auto nextState = *paused ? PlaybackState::Paused : PlaybackState::Playing;
                if (ctx.currentState != nextState && (ctx.currentState == PlaybackState::Playing ||
                                                      ctx.currentState == PlaybackState::Paused)) {
                    out.emplace_back(events::StateChanged{ctx.currentState, nextState});
                }
                return out;
            }
            AURORA_LOG_DEBUG(logger, "mpv.mapper", "ignoring non-bool pause property");
            return out;
        }
        if (ev.propertyName == "paused-for-cache") {
            if (const auto* buffering = std::get_if<bool>(&*ev.propertyValue)) {
                out.emplace_back(events::BufferingChanged{*buffering, std::nullopt});
                if (*buffering && ctx.currentState == PlaybackState::Playing) {
                    out.emplace_back(
                        events::StateChanged{ctx.currentState, PlaybackState::Buffering});
                } else if (!*buffering && ctx.currentState == PlaybackState::Buffering) {
                    out.emplace_back(
                        events::StateChanged{ctx.currentState, PlaybackState::Playing});
                }
                return out;
            }
            AURORA_LOG_DEBUG(logger, "mpv.mapper", "ignoring non-bool paused-for-cache property");
            return out;
        }
        out.emplace_back(events::PropertyChanged{ev.propertyName, *ev.propertyValue});
        return out;

    case MpvRawEventType::LogMessage:
        AURORA_LOG_DEBUG(logger, "mpv.core", "mpv log", makeField("prefix", ev.logPrefix),
                         makeField("text", redactSensitiveText(ev.logText)));
        return out;

    case MpvRawEventType::ClientMessage:
        if (ev.clientArgs.empty()) {
            AURORA_LOG_DEBUG(logger, "mpv.mapper", "ignoring empty client-message");
            return out;
        }
        out.emplace_back(
            events::PropertyChanged{"client-message", PropertyValue{ev.clientArgs.front()}});
        return out;

    case MpvRawEventType::Unknown:
    default:
        AURORA_LOG_DEBUG(logger, "mpv.mapper", "ignoring unknown mpv event");
        return out;
    }
}

} // namespace aurora::playback::mpv
