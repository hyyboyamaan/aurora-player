#include "MpvError.hpp"

#include "aurora/domain/errors/Redaction.hpp"

#include <mpv/client.h>

#include <string>

namespace aurora::playback::mpv {

using namespace aurora::domain::errors;

Error translateMpvError(int mpvErr, std::string_view operation) {
    ErrorCode code = ErrorCode::PlaybackDecoderError;
    std::string key = "error.playback.unknown";
    bool retryable = false;

    switch (mpvErr) {
    case MPV_ERROR_UNINITIALIZED:
        code = ErrorCode::InternalInvalidState;
        key = "error.engine.uninitialized";
        break;
    case MPV_ERROR_NOMEM:
        code = ErrorCode::InternalUnexpected;
        key = "error.engine.out_of_memory";
        break;
    case MPV_ERROR_INVALID_PARAMETER:
    case MPV_ERROR_OPTION_NOT_FOUND:
    case MPV_ERROR_OPTION_FORMAT:
    case MPV_ERROR_OPTION_ERROR:
    case MPV_ERROR_PROPERTY_NOT_FOUND:
    case MPV_ERROR_PROPERTY_FORMAT:
    case MPV_ERROR_PROPERTY_UNAVAILABLE:
    case MPV_ERROR_PROPERTY_ERROR:
        code = ErrorCode::ConfigurationInvalid;
        key = "error.playback.invalid_property_or_option";
        break;
    case MPV_ERROR_LOADING_FAILED:
        code = ErrorCode::PlaybackOpenFailed;
        key = "error.playback.open_failed";
        retryable = true;
        break;
    case MPV_ERROR_AO_INIT_FAILED:
    case MPV_ERROR_VO_INIT_FAILED:
        code = ErrorCode::PlaybackInitFailed;
        key = "error.playback.device_init_failed";
        break;
    case MPV_ERROR_COMMAND:
    case MPV_ERROR_GENERIC:
    default:
        code = ErrorCode::PlaybackDecoderError;
        key = "error.playback.command_failed";
        break;
    }

    const char* rawMsg = mpv_error_string(mpvErr);
    const std::string detail = std::string(operation) + ": " +
                               redactSensitiveText(rawMsg != nullptr ? rawMsg : "unknown mpv error");
    return makeError(code, std::move(key), detail, retryable);
}

} // namespace aurora::playback::mpv
