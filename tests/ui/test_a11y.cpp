#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"
#include "aurora/ui/bridge/ShortcutController.hpp"
#include "aurora/ui/bridge/Theme.hpp"

#include <QAccessible>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest/QtTest>

using namespace aurora::app;
using namespace aurora::app::concurrency;
using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::ui::bridge;

namespace {

class A11yMockPlaybackService final : public IPlaybackService {
  public:
    void open(const PlaybackOpenRequest&, CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void play(CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void pause(CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void stop(CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void seek(const PlaybackSeekTarget&, CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    Result<void> setVolume(double) override {
        return Result<void>::ok();
    }
    Result<void> setMute(bool) override {
        return Result<void>::ok();
    }
    Result<void> setSpeed(double) override {
        return Result<void>::ok();
    }
    Result<void> selectTrack(TrackKind, std::optional<std::int64_t>) override {
        return Result<void>::ok();
    }
    void addExternalSubtitle(const MediaLocator&, bool, CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    Result<void> removeExternalSubtitle(std::int64_t) override {
        return Result<void>::ok();
    }
    Result<std::uint64_t> enqueue(MediaItem) override {
        return Result<std::uint64_t>::ok(1);
    }
    Result<void> removeFromQueue(std::size_t) override {
        return Result<void>::ok();
    }
    void next(CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void previous(CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    [[nodiscard]] PlaybackState state() const noexcept override {
        return PlaybackState::Playing;
    }
    [[nodiscard]] PlaybackPosition position() const noexcept override {
        return {};
    }
    [[nodiscard]] PlaybackCapabilities capabilities() const noexcept override {
        return {};
    }
    [[nodiscard]] std::vector<TrackInfo> tracks() const override {
        return {};
    }
};

} // namespace

class A11yTests final : public QObject {
    Q_OBJECT

  private slots:
    void coreControlsHaveAccessibleNamesAndLiveRegion() {
        ManualDispatcher dispatcher;
        A11yMockPlaybackService service;
        PlaybackViewModel vm(&service, &dispatcher);
        ShortcutController shortcuts(&vm);

        QQuickView view;
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(960, 600);
        QQmlComponent component(view.engine(),
                                QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/PlayerScreen.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QObject* obj = component.createWithInitialProperties({
            {QStringLiteral("viewModel"), QVariant::fromValue(&vm)},
            {QStringLiteral("shortcutController"), QVariant::fromValue(&shortcuts)},
        });
        auto* rootItem = qobject_cast<QQuickItem*>(obj);
        QVERIFY(rootItem != nullptr);
        view.setContent(QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/PlayerScreen.qml")), &component,
                        rootItem);
        view.show();
        QCoreApplication::processEvents();

        vm.postStateUpdate(PlaybackState::Playing);
        QCoreApplication::processEvents();

        auto* playBtn = rootItem->findChild<QQuickItem*>(QStringLiteral("playPauseButton"));
        auto* liveRegion = rootItem->findChild<QQuickItem*>(QStringLiteral("a11yLiveRegion"));
        QVERIFY(playBtn != nullptr);
        QVERIFY(liveRegion != nullptr);
        QVERIFY(!playBtn->property("accessibleName").toString().isEmpty());
        QVERIFY(playBtn->activeFocusOnTab());
    }

    void dialogTrapsFocusAndRestoresOnCloseAndFocusRingsRemainVisibleInAllThemes() {
        QQuickView view;
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(700, 480);
        QQmlComponent hostComp(view.engine());
        hostComp.setData(
            QByteArrayLiteral(
                "import QtQuick\n"
                "import Aurora.Ui 1.0\n"
                "Item {\n"
                "  width: 700; height: 480\n"
                "  AuroraButton { id: triggerBtn; objectName: 'triggerBtn'; text: 'Trigger' }\n"
                "  AuroraDialog { id: dlg; objectName: 'dlg'; title: 'Confirm'; message: "
                "'Proceed?' }\n"
                "}\n"),
            QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/A11yHost.qml")));
        QVERIFY2(hostComp.isReady(), qPrintable(hostComp.errorString()));

        auto* host = qobject_cast<QQuickItem*>(hostComp.create());
        QVERIFY(host != nullptr);
        view.setContent(QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/A11yHost.qml")), &hostComp,
                        host);
        view.show();
        QCoreApplication::processEvents();

        auto* triggerBtn = host->findChild<QQuickItem*>(QStringLiteral("triggerBtn"));
        auto* dlg = host->findChild<QQuickItem*>(QStringLiteral("dlg"));
        QVERIFY(triggerBtn != nullptr);
        QVERIFY(dlg != nullptr);

        triggerBtn->forceActiveFocus();
        QCoreApplication::processEvents();
        QVERIFY(triggerBtn->hasActiveFocus());

        QVERIFY(QMetaObject::invokeMethod(dlg, "openDialog"));
        QCoreApplication::processEvents();
        QVERIFY(dlg->property("open").toBool());
        QVERIFY(!triggerBtn->hasActiveFocus());

        // Tab stays inside dialog.
        QTest::keyClick(&view, Qt::Key_Tab);
        QCoreApplication::processEvents();
        QVERIFY(dlg->property("open").toBool());
        QVERIFY(!triggerBtn->hasActiveFocus());

        // Esc closes dialog and restores focus to triggerBtn.
        QTest::keyClick(&view, Qt::Key_Escape);
        QCoreApplication::processEvents();
        QVERIFY(!dlg->property("open").toBool());
        QVERIFY(triggerBtn->hasActiveFocus());

        Theme theme;
        for (const QString& mode :
             {QStringLiteral("light"), QStringLiteral("dark"), QStringLiteral("highContrast")}) {
            theme.setThemeMode(mode);
            QVERIFY(theme.focusRing().isValid());
            QVERIFY(theme.focusRing() != theme.surface());
        }
    }
};

QTEST_MAIN(A11yTests)
#include "test_a11y.moc"
