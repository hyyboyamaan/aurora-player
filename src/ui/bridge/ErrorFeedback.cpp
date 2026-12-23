#include "aurora/ui/bridge/ErrorFeedback.hpp"

#include <chrono>

namespace aurora::ui::bridge {

using namespace aurora::domain::errors;

namespace {

[[nodiscard]] std::int64_t defaultSteadyNowMs() noexcept {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

struct MappingEntry {
    const char* messageKey;
    const char* displayMessage;
    FeedbackSeverity severity;
    RecoveryAction action;
};

[[nodiscard]] MappingEntry lookupErrorCode(ErrorCode code) noexcept {
    switch (code) {
    case ErrorCode::FileNotFound:
        return {"error.file.not_found", "Cannot open file: file was not found.",
                FeedbackSeverity::Error, RecoveryAction::ChooseAnotherFile};
    case ErrorCode::FilePermissionDenied:
        return {"error.file.permission_denied", "Cannot open file: permission denied.",
                FeedbackSeverity::Error, RecoveryAction::ChooseAnotherFile};
    case ErrorCode::FileReadFailed:
        return {"error.file.read_failed", "Could not read the selected file.",
                FeedbackSeverity::Error, RecoveryAction::Retry};
    case ErrorCode::FileWriteFailed:
        return {"error.file.write_failed", "Could not save file changes.", FeedbackSeverity::Error,
                RecoveryAction::Retry};
    case ErrorCode::FileUnsupportedFormat:
        return {"error.file.unsupported_format", "This media format or codec is not supported.",
                FeedbackSeverity::Error, RecoveryAction::ChooseAnotherFile};
    case ErrorCode::PlaybackInitFailed:
        return {"error.playback.init_failed", "Playback engine failed to initialize.",
                FeedbackSeverity::Error, RecoveryAction::Retry};
    case ErrorCode::PlaybackOpenFailed:
        return {"error.playback.open_failed", "Unable to open this media item.",
                FeedbackSeverity::Error, RecoveryAction::ChooseAnotherFile};
    case ErrorCode::PlaybackSeekFailed:
        return {"error.playback.seek_failed", "Seeking is unavailable at this position.",
                FeedbackSeverity::Warning, RecoveryAction::Dismiss};
    case ErrorCode::PlaybackDecoderError:
        return {"error.playback.decoder_error", "Media decoding failed during playback.",
                FeedbackSeverity::Error, RecoveryAction::ChooseAnotherFile};
    case ErrorCode::PlaybackTrackNotFound:
        return {"error.playback.track_not_found",
                "Selected audio or subtitle track is unavailable.", FeedbackSeverity::Warning,
                RecoveryAction::Dismiss};
    case ErrorCode::PlatformUnavailable:
        return {"error.platform.unavailable", "Requested system feature is unavailable here.",
                FeedbackSeverity::Warning, RecoveryAction::Dismiss};
    case ErrorCode::PlatformPermissionDenied:
        return {"error.platform.permission_denied",
                "System permission is required for this action.", FeedbackSeverity::Error,
                RecoveryAction::OpenSettings};
    case ErrorCode::PlatformDialogCancelled:
        return {"error.platform.dialog_cancelled", "Selection cancelled.", FeedbackSeverity::Info,
                RecoveryAction::None};
    case ErrorCode::PersistenceOpenFailed:
        return {"error.persistence.open_failed", "Could not open local application storage.",
                FeedbackSeverity::Error, RecoveryAction::OpenSettings};
    case ErrorCode::PersistenceQueryFailed:
        return {"error.persistence.query_failed", "Could not read saved application data.",
                FeedbackSeverity::Warning, RecoveryAction::Retry};
    case ErrorCode::PersistenceMigrationFailed:
        return {"error.persistence.migration_failed", "Application data migration failed.",
                FeedbackSeverity::Error, RecoveryAction::OpenSettings};
    case ErrorCode::PersistenceCorruptData:
        return {"error.persistence.corrupt_data", "Saved data was corrupted and reset safely.",
                FeedbackSeverity::Error, RecoveryAction::OpenSettings};
    case ErrorCode::ConfigurationInvalid:
        return {"error.config.invalid", "Invalid configuration value.", FeedbackSeverity::Warning,
                RecoveryAction::OpenSettings};
    case ErrorCode::ConfigurationMissingKey:
        return {"error.config.missing_key", "A required configuration value is missing.",
                FeedbackSeverity::Warning, RecoveryAction::OpenSettings};
    case ErrorCode::NetworkUnreachable:
        return {"error.network.unreachable", "Network destination is unreachable.",
                FeedbackSeverity::Error, RecoveryAction::Retry};
    case ErrorCode::NetworkTimeout:
        return {"error.network.timeout", "Network request timed out.", FeedbackSeverity::Error,
                RecoveryAction::Retry};
    case ErrorCode::NetworkInvalidUrl:
        return {"error.network.invalid_url", "The provided URL is invalid or unsupported.",
                FeedbackSeverity::Error, RecoveryAction::ChooseAnotherFile};
    case ErrorCode::NetworkHttpError:
        return {"error.network.http_error", "Remote server returned an HTTP error.",
                FeedbackSeverity::Error, RecoveryAction::Retry};
    case ErrorCode::InternalUnexpected:
        return {"error.internal.unexpected", "An unexpected internal error occurred.",
                FeedbackSeverity::Error, RecoveryAction::Dismiss};
    case ErrorCode::InternalInvalidState:
        return {"error.internal.invalid_state",
                "Action is not valid in the current playback state.", FeedbackSeverity::Warning,
                RecoveryAction::Dismiss};
    case ErrorCode::InternalNotImplemented:
        return {"error.internal.not_implemented", "This feature is not yet implemented.",
                FeedbackSeverity::Info, RecoveryAction::Dismiss};
    }
    return {"error.internal.unexpected", "An unexpected internal error occurred.",
            FeedbackSeverity::Error, RecoveryAction::Dismiss};
}

} // namespace

QString ErrorFeedbackMapper::actionLabelFor(RecoveryAction action) {
    switch (action) {
    case RecoveryAction::None:
        return {};
    case RecoveryAction::Retry:
        return QStringLiteral("Retry");
    case RecoveryAction::ChooseAnotherFile:
        return QStringLiteral("Choose Another File");
    case RecoveryAction::OpenSettings:
        return QStringLiteral("Open Settings");
    case RecoveryAction::Dismiss:
        return QStringLiteral("Dismiss");
    }
    return {};
}

ErrorPresentation ErrorFeedbackMapper::map(const Error& err) {
    const MappingEntry entry = lookupErrorCode(err.code);
    ErrorPresentation out;
    out.code = err.code;
    out.messageKey = err.userMessageKey.empty()
                         ? QString::fromLatin1(entry.messageKey)
                         : QString::fromUtf8(err.userMessageKey.data(),
                                             static_cast<qsizetype>(err.userMessageKey.size()));
    out.displayMessage = QString::fromLatin1(entry.displayMessage);
    out.severity = entry.severity;
    out.recoveryAction = entry.action;
    out.actionLabel = actionLabelFor(entry.action);
    // Always use redacted formatting by default (no raw paths/URLs/credentials).
    const std::string redacted = err.format(false);
    out.redactedDetails =
        QString::fromUtf8(redacted.data(), static_cast<qsizetype>(redacted.size()));
    return out;
}

ErrorFeedbackController::ErrorFeedbackController(QObject* parent) : QObject(parent) {}

std::int64_t ErrorFeedbackController::nowMs() const noexcept {
    return clock_ != nullptr ? clock_->steadyNowMs() : defaultSteadyNowMs();
}

void ErrorFeedbackController::reportError(const Error& err) {
    const ErrorPresentation pres = ErrorFeedbackMapper::map(err);
    if (pres.recoveryAction == RecoveryAction::None && pres.severity == FeedbackSeverity::Info) {
        return;
    }

    const std::int64_t now = nowMs();
    if (bannerVisible_ && lastCode_ == pres.code && lastMessageKey_ == pres.messageKey &&
        (now - lastErrorAtMs_) <= kDedupeWindowMs) {
        ++repeatCount_;
        lastErrorAtMs_ = now;
        bannerMessage_ = QStringLiteral("%1 (x%2)").arg(bannerBaseMessage_).arg(repeatCount_);
        emit bannerChanged();
        return;
    }

    lastCode_ = pres.code;
    lastMessageKey_ = pres.messageKey;
    lastErrorAtMs_ = now;
    repeatCount_ = 1;
    bannerBaseMessage_ = pres.displayMessage;
    bannerMessage_ = pres.displayMessage;
    bannerTone_ = (pres.severity == FeedbackSeverity::Error) ? QStringLiteral("danger")
                                                             : QStringLiteral("info");
    bannerAction_ = pres.recoveryAction;
    bannerActionLabel_ = pres.actionLabel;
    bannerDetails_ = pres.redactedDetails;
    bannerVisible_ = true;
    emit bannerChanged();
}

void ErrorFeedbackController::dismissBanner() {
    if (!bannerVisible_) {
        return;
    }
    bannerVisible_ = false;
    bannerMessage_.clear();
    bannerDetails_.clear();
    bannerActionLabel_.clear();
    bannerAction_ = RecoveryAction::None;
    repeatCount_ = 1;
    emit bannerChanged();
}

bool ErrorFeedbackController::showToast(const QString& message) {
    if (message.trimmed().isEmpty()) {
        return false;
    }
    const std::int64_t now = nowMs();
    if ((now - lastToastAtMs_) < kToastRateLimitMs && toastVisible_) {
        return false;
    }
    lastToastAtMs_ = now;
    toastMessage_ = message;
    toastVisible_ = true;
    emit toastChanged();
    return true;
}

void ErrorFeedbackController::dismissToast() {
    if (!toastVisible_) {
        return;
    }
    toastVisible_ = false;
    toastMessage_.clear();
    emit toastChanged();
}

void ErrorFeedbackController::beginLoading() {
    loadingActive_ = true;
    loadingIndicatorVisible_ = false;
    loadingStartedAtMs_ = nowMs();
    emit loadingChanged();
}

void ErrorFeedbackController::tickLoading() {
    if (!loadingActive_ || loadingIndicatorVisible_) {
        return;
    }
    if ((nowMs() - loadingStartedAtMs_) > kLoadingDelayMs) {
        loadingIndicatorVisible_ = true;
        emit loadingChanged();
    }
}

void ErrorFeedbackController::finishLoading() {
    if (!loadingActive_ && !loadingIndicatorVisible_) {
        return;
    }
    loadingActive_ = false;
    loadingIndicatorVisible_ = false;
    emit loadingChanged();
}

void ErrorFeedbackController::cancelLoading() {
    if (!loadingActive_ && !loadingIndicatorVisible_) {
        return;
    }
    loadingActive_ = false;
    loadingIndicatorVisible_ = false;
    emit loadingChanged();
    emit loadingCancelled();
}

} // namespace aurora::ui::bridge
