#pragma once

#include <cstdint>
#include <string_view>

namespace aurora::domain::errors {

enum class ErrorCategory : std::uint8_t {
    File = 1,
    Playback = 2,
    Platform = 3,
    Persistence = 4,
    Configuration = 5,
    Network = 6,
    Internal = 9,
};

enum class ErrorCode : std::uint32_t {
    // File (1000-1999)
    FileNotFound = 1001,
    FilePermissionDenied = 1002,
    FileReadFailed = 1003,
    FileWriteFailed = 1004,
    FileUnsupportedFormat = 1005,

    // Playback (2000-2999)
    PlaybackInitFailed = 2001,
    PlaybackOpenFailed = 2002,
    PlaybackSeekFailed = 2003,
    PlaybackDecoderError = 2004,
    PlaybackTrackNotFound = 2005,

    // Platform (3000-3999)
    PlatformUnavailable = 3001,
    PlatformPermissionDenied = 3002,
    PlatformDialogCancelled = 3003,

    // Persistence (4000-4999)
    PersistenceOpenFailed = 4001,
    PersistenceQueryFailed = 4002,
    PersistenceMigrationFailed = 4003,
    PersistenceCorruptData = 4004,

    // Configuration (5000-5999)
    ConfigurationInvalid = 5001,
    ConfigurationMissingKey = 5002,

    // Network (6000-6999)
    NetworkUnreachable = 6001,
    NetworkTimeout = 6002,
    NetworkInvalidUrl = 6003,
    NetworkHttpError = 6004,

    // Internal (9000-9999)
    InternalUnexpected = 9001,
    InternalInvalidState = 9002,
    InternalNotImplemented = 9003,
};

[[nodiscard]] constexpr ErrorCategory categoryOf(ErrorCode code) noexcept {
    const auto raw = static_cast<std::uint32_t>(code);
    const auto bucket = raw / 1000U;
    switch (bucket) {
    case 1:
        return ErrorCategory::File;
    case 2:
        return ErrorCategory::Playback;
    case 3:
        return ErrorCategory::Platform;
    case 4:
        return ErrorCategory::Persistence;
    case 5:
        return ErrorCategory::Configuration;
    case 6:
        return ErrorCategory::Network;
    default:
        return ErrorCategory::Internal;
    }
}

[[nodiscard]] constexpr std::string_view toString(ErrorCategory category) noexcept {
    switch (category) {
    case ErrorCategory::File:
        return "File";
    case ErrorCategory::Playback:
        return "Playback";
    case ErrorCategory::Platform:
        return "Platform";
    case ErrorCategory::Persistence:
        return "Persistence";
    case ErrorCategory::Configuration:
        return "Configuration";
    case ErrorCategory::Network:
        return "Network";
    case ErrorCategory::Internal:
        return "Internal";
    }
    return "Internal";
}

[[nodiscard]] constexpr std::string_view toString(ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::FileNotFound:
        return "FileNotFound";
    case ErrorCode::FilePermissionDenied:
        return "FilePermissionDenied";
    case ErrorCode::FileReadFailed:
        return "FileReadFailed";
    case ErrorCode::FileWriteFailed:
        return "FileWriteFailed";
    case ErrorCode::FileUnsupportedFormat:
        return "FileUnsupportedFormat";
    case ErrorCode::PlaybackInitFailed:
        return "PlaybackInitFailed";
    case ErrorCode::PlaybackOpenFailed:
        return "PlaybackOpenFailed";
    case ErrorCode::PlaybackSeekFailed:
        return "PlaybackSeekFailed";
    case ErrorCode::PlaybackDecoderError:
        return "PlaybackDecoderError";
    case ErrorCode::PlaybackTrackNotFound:
        return "PlaybackTrackNotFound";
    case ErrorCode::PlatformUnavailable:
        return "PlatformUnavailable";
    case ErrorCode::PlatformPermissionDenied:
        return "PlatformPermissionDenied";
    case ErrorCode::PlatformDialogCancelled:
        return "PlatformDialogCancelled";
    case ErrorCode::PersistenceOpenFailed:
        return "PersistenceOpenFailed";
    case ErrorCode::PersistenceQueryFailed:
        return "PersistenceQueryFailed";
    case ErrorCode::PersistenceMigrationFailed:
        return "PersistenceMigrationFailed";
    case ErrorCode::PersistenceCorruptData:
        return "PersistenceCorruptData";
    case ErrorCode::ConfigurationInvalid:
        return "ConfigurationInvalid";
    case ErrorCode::ConfigurationMissingKey:
        return "ConfigurationMissingKey";
    case ErrorCode::NetworkUnreachable:
        return "NetworkUnreachable";
    case ErrorCode::NetworkTimeout:
        return "NetworkTimeout";
    case ErrorCode::NetworkInvalidUrl:
        return "NetworkInvalidUrl";
    case ErrorCode::NetworkHttpError:
        return "NetworkHttpError";
    case ErrorCode::InternalUnexpected:
        return "InternalUnexpected";
    case ErrorCode::InternalInvalidState:
        return "InternalInvalidState";
    case ErrorCode::InternalNotImplemented:
        return "InternalNotImplemented";
    }
    return "InternalUnexpected";
}

} // namespace aurora::domain::errors
