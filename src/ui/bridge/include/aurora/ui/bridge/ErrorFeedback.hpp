#pragma once

#include "aurora/app/ISystemServices.hpp"
#include "aurora/domain/errors/Error.hpp"
#include "aurora/domain/errors/ErrorCode.hpp"

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>
#include <cstdint>
#include <string>

namespace aurora::ui::bridge {

enum class FeedbackSeverity {
    Info = 0,
    Warning = 1,
    Error = 2,
};

enum class RecoveryAction {
    None = 0,
    Retry = 1,
    ChooseAnotherFile = 2,
    OpenSettings = 3,
    Dismiss = 4,
};

struct ErrorPresentation {
    aurora::domain::errors::ErrorCode code{aurora::domain::errors::ErrorCode::InternalUnexpected};
    QString messageKey{};
    QString displayMessage{};
    QString actionLabel{};
    QString redactedDetails{};
    FeedbackSeverity severity{FeedbackSeverity::Error};
    RecoveryAction recoveryAction{RecoveryAction::Dismiss};
};

/// Exhaustively maps every domain ErrorCode to a user-safe message key, severity, and recovery
/// action. Never exposes raw paths or credentials in default details.
class ErrorFeedbackMapper {
  public:
    [[nodiscard]] static ErrorPresentation map(const aurora::domain::errors::Error& err);
    [[nodiscard]] static QString actionLabelFor(RecoveryAction action);
};

/// Coordinates non-blocking inline banners, rate-limited toasts, deduplication, and delayed (>400
/// ms) loading state.
class ErrorFeedbackController : public QObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool bannerVisible READ bannerVisible NOTIFY bannerChanged)
    Q_PROPERTY(QString bannerMessage READ bannerMessage NOTIFY bannerChanged)
    Q_PROPERTY(QString bannerTone READ bannerTone NOTIFY bannerChanged)
    Q_PROPERTY(QString bannerActionLabel READ bannerActionLabel NOTIFY bannerChanged)
    Q_PROPERTY(int bannerActionId READ bannerActionId NOTIFY bannerChanged)
    Q_PROPERTY(QString bannerDetails READ bannerDetails NOTIFY bannerChanged)
    Q_PROPERTY(int repeatCount READ repeatCount NOTIFY bannerChanged)

    Q_PROPERTY(bool toastVisible READ toastVisible NOTIFY toastChanged)
    Q_PROPERTY(QString toastMessage READ toastMessage NOTIFY toastChanged)

    Q_PROPERTY(bool loadingActive READ loadingActive NOTIFY loadingChanged)
    Q_PROPERTY(bool loadingIndicatorVisible READ loadingIndicatorVisible NOTIFY loadingChanged)

  public:
    static constexpr std::int64_t kDedupeWindowMs = 5000;
    static constexpr std::int64_t kToastRateLimitMs = 1500;
    static constexpr std::int64_t kLoadingDelayMs = 400;

    explicit ErrorFeedbackController(QObject* parent = nullptr);

    void setClock(const aurora::app::IClock* clock) noexcept {
        clock_ = clock;
    }

    [[nodiscard]] bool bannerVisible() const noexcept {
        return bannerVisible_;
    }
    [[nodiscard]] QString bannerMessage() const noexcept {
        return bannerMessage_;
    }
    [[nodiscard]] QString bannerTone() const noexcept {
        return bannerTone_;
    }
    [[nodiscard]] QString bannerActionLabel() const noexcept {
        return bannerActionLabel_;
    }
    [[nodiscard]] int bannerActionId() const noexcept {
        return static_cast<int>(bannerAction_);
    }
    [[nodiscard]] QString bannerDetails() const noexcept {
        return bannerDetails_;
    }
    [[nodiscard]] int repeatCount() const noexcept {
        return repeatCount_;
    }

    [[nodiscard]] bool toastVisible() const noexcept {
        return toastVisible_;
    }
    [[nodiscard]] QString toastMessage() const noexcept {
        return toastMessage_;
    }

    [[nodiscard]] bool loadingActive() const noexcept {
        return loadingActive_;
    }
    [[nodiscard]] bool loadingIndicatorVisible() const noexcept {
        return loadingIndicatorVisible_;
    }

    void reportError(const aurora::domain::errors::Error& err);
    Q_INVOKABLE void dismissBanner();
    Q_INVOKABLE bool showToast(const QString& message);
    Q_INVOKABLE void dismissToast();
    Q_INVOKABLE void beginLoading();
    Q_INVOKABLE void tickLoading();
    Q_INVOKABLE void finishLoading();
    Q_INVOKABLE void cancelLoading();

  signals:
    void bannerChanged();
    void toastChanged();
    void loadingChanged();
    void loadingCancelled();

  private:
    [[nodiscard]] std::int64_t nowMs() const noexcept;

    const aurora::app::IClock* clock_{nullptr};

    bool bannerVisible_{false};
    aurora::domain::errors::ErrorCode lastCode_{
        aurora::domain::errors::ErrorCode::InternalUnexpected};
    QString lastMessageKey_{};
    QString bannerBaseMessage_{};
    QString bannerMessage_{};
    QString bannerTone_{QStringLiteral("danger")};
    QString bannerActionLabel_{};
    RecoveryAction bannerAction_{RecoveryAction::None};
    QString bannerDetails_{};
    int repeatCount_{1};
    std::int64_t lastErrorAtMs_{-100000};

    bool toastVisible_{false};
    QString toastMessage_{};
    std::int64_t lastToastAtMs_{-100000};

    bool loadingActive_{false};
    bool loadingIndicatorVisible_{false};
    std::int64_t loadingStartedAtMs_{0};
};

} // namespace aurora::ui::bridge
