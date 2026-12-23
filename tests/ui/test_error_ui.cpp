#include "aurora/app/ISystemServices.hpp"
#include "aurora/domain/errors/Error.hpp"
#include "aurora/domain/errors/ErrorCode.hpp"
#include "aurora/ui/bridge/ErrorFeedback.hpp"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest/QtTest>
#include <array>

using namespace aurora::domain::errors;
using namespace aurora::ui::bridge;

namespace {

class FakeFeedbackClock final : public aurora::app::IClock {
  public:
    std::int64_t steadyMs{1000};

    [[nodiscard]] std::int64_t nowEpochMs() const noexcept override {
        return steadyMs;
    }

    [[nodiscard]] std::int64_t steadyNowMs() const noexcept override {
        return steadyMs;
    }
};

} // namespace

class ErrorUiTests final : public QObject {
    Q_OBJECT

  private slots:
    void everyErrorCodeHasMessageKeyAndRecoveryAction() {
        constexpr std::array<ErrorCode, 26> kAllCodes = {
            ErrorCode::FileNotFound,
            ErrorCode::FilePermissionDenied,
            ErrorCode::FileReadFailed,
            ErrorCode::FileWriteFailed,
            ErrorCode::FileUnsupportedFormat,
            ErrorCode::PlaybackInitFailed,
            ErrorCode::PlaybackOpenFailed,
            ErrorCode::PlaybackSeekFailed,
            ErrorCode::PlaybackDecoderError,
            ErrorCode::PlaybackTrackNotFound,
            ErrorCode::PlatformUnavailable,
            ErrorCode::PlatformPermissionDenied,
            ErrorCode::PlatformDialogCancelled,
            ErrorCode::PersistenceOpenFailed,
            ErrorCode::PersistenceQueryFailed,
            ErrorCode::PersistenceMigrationFailed,
            ErrorCode::PersistenceCorruptData,
            ErrorCode::ConfigurationInvalid,
            ErrorCode::ConfigurationMissingKey,
            ErrorCode::NetworkUnreachable,
            ErrorCode::NetworkTimeout,
            ErrorCode::NetworkInvalidUrl,
            ErrorCode::NetworkHttpError,
            ErrorCode::InternalUnexpected,
            ErrorCode::InternalInvalidState,
            ErrorCode::InternalNotImplemented,
        };

        for (const ErrorCode code : kAllCodes) {
            const Error err = makeError(code, "", "C:/secret/user/path/movie.mkv", true);
            const ErrorPresentation pres = ErrorFeedbackMapper::map(err);
            QVERIFY(!pres.messageKey.isEmpty());
            QVERIFY(!pres.displayMessage.isEmpty());
            if (code != ErrorCode::PlatformDialogCancelled) {
                QVERIFY(pres.recoveryAction != RecoveryAction::None);
                QVERIFY(!pres.actionLabel.isEmpty());
            }
            // Redacted details must never expose raw Windows/POSIX paths.
            QVERIFY(!pres.redactedDetails.contains(QStringLiteral("C:/secret")));
        }
    }

    void deduplicatesBannersRateLimitsToastsAndDelaysLoadingIndicator() {
        FakeFeedbackClock clock;
        ErrorFeedbackController ctrl;
        ctrl.setClock(&clock);

        const Error openErr =
            makeError(ErrorCode::PlaybackOpenFailed, "error.playback.open_failed", "open failed");
        ctrl.reportError(openErr);
        QVERIFY(ctrl.bannerVisible());
        QCOMPARE(ctrl.repeatCount(), 1);
        QCOMPARE(ctrl.bannerActionLabel(), QStringLiteral("Choose Another File"));

        clock.steadyMs += 1000;
        ctrl.reportError(openErr);
        QCOMPARE(ctrl.repeatCount(), 2);
        QVERIFY(ctrl.bannerMessage().contains(QStringLiteral("(x2)")));

        // Toast rate limit: immediate second toast is suppressed until window elapses.
        QVERIFY(ctrl.showToast(QStringLiteral("Saved")));
        QVERIFY(!ctrl.showToast(QStringLiteral("Duplicate toast")));
        clock.steadyMs += ErrorFeedbackController::kToastRateLimitMs;
        QVERIFY(ctrl.showToast(QStringLiteral("Next toast")));

        // Delayed loading indicator: hidden at <= 400 ms, visible after > 400 ms.
        ctrl.beginLoading();
        QVERIFY(ctrl.loadingActive());
        QVERIFY(!ctrl.loadingIndicatorVisible());

        clock.steadyMs += 400;
        ctrl.tickLoading();
        QVERIFY(!ctrl.loadingIndicatorVisible());

        clock.steadyMs += 1;
        ctrl.tickLoading();
        QVERIFY(ctrl.loadingIndicatorVisible());

        QSignalSpy cancelledSpy(&ctrl, &ErrorFeedbackController::loadingCancelled);
        ctrl.cancelLoading();
        QCOMPARE(cancelledSpy.count(), 1);
        QVERIFY(!ctrl.loadingActive());
        QVERIFY(!ctrl.loadingIndicatorVisible());
    }

    void bannerQmlRendersActionAndExpandableRedactedDetails() {
        QQuickView view;
        view.resize(700, 220);
        QQmlComponent component(view.engine(),
                                QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/AuroraBanner.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));

        QObject* obj = component.createWithInitialProperties({
            {QStringLiteral("text"), QStringLiteral("Unable to open media.")},
            {QStringLiteral("tone"), QStringLiteral("danger")},
            {QStringLiteral("actionLabel"), QStringLiteral("Choose Another File")},
            {QStringLiteral("detailsText"), QStringLiteral("[Playback:2002] redacted")},
        });
        auto* item = qobject_cast<QQuickItem*>(obj);
        QVERIFY(item != nullptr);
        view.setContent(QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/AuroraBanner.qml")), &component,
                        item);
        view.show();
        QCoreApplication::processEvents();

        auto* detailsText = item->findChild<QQuickItem*>(QStringLiteral("bannerDetailsText"));
        QVERIFY(detailsText != nullptr);
        QVERIFY(!detailsText->isVisible());

        item->setProperty("detailsExpanded", true);
        QCoreApplication::processEvents();
        QVERIFY(detailsText->isVisible());
    }
};

QTEST_MAIN(ErrorUiTests)
#include "test_error_ui.moc"
