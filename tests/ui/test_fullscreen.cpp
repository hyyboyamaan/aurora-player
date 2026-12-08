#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/ISystemServices.hpp"
#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"
#include "aurora/ui/bridge/ShortcutController.hpp"
#include "aurora/ui/bridge/Theme.hpp"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest/QtTest>
#include <cstdint>
#include <memory>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::concurrency;
using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::ui::bridge;

namespace {

class FakeOverlayClock final : public IClock {
  public:
    std::int64_t steadyMs{1000};

    [[nodiscard]] std::int64_t nowEpochMs() const noexcept override {
        return steadyMs;
    }

    [[nodiscard]] std::int64_t steadyNowMs() const noexcept override {
        return steadyMs;
    }
};

class FullscreenMockPlaybackService final : public IPlaybackService {
  public:
    std::vector<std::int64_t> subtitleMargins{};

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
    Result<void> adjustSubDelay(std::chrono::milliseconds) override {
        return Result<void>::ok();
    }
    Result<void> setSubtitleMarginY(std::int64_t marginPx) override {
        subtitleMargins.push_back(marginPx);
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
        return PlaybackCapabilities(PlaybackCapability::Seek | PlaybackCapability::Speed);
    }
    [[nodiscard]] std::vector<TrackInfo> tracks() const override {
        return {};
    }
};

struct PlayerScreenHarness {
    ManualDispatcher dispatcher{};
    FullscreenMockPlaybackService service{};
    PlaybackViewModel viewModel{&service, &dispatcher};
    ShortcutController shortcuts{};
    QQuickView view{};
    QQuickItem* rootItem{nullptr};

    bool init() {
        shortcuts.setViewModel(&viewModel);
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(960, 600);
        QQmlComponent component(view.engine(),
                                QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/PlayerScreen.qml")));
        if (!component.isReady()) {
            qWarning() << "PlayerScreen load errors:" << component.errors();
            return false;
        }
        QObject* obj = component.createWithInitialProperties({
            {QStringLiteral("viewModel"), QVariant::fromValue(&viewModel)},
            {QStringLiteral("shortcutController"), QVariant::fromValue(&shortcuts)},
        });
        rootItem = qobject_cast<QQuickItem*>(obj);
        if (!rootItem) {
            return false;
        }
        view.setContent(QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/PlayerScreen.qml")), &component,
                        rootItem);
        view.show();
        QCoreApplication::processEvents();
        return true;
    }
};

} // namespace

class FullscreenTests final : public QObject {
    Q_OBJECT

  private slots:
    void autoHideTimingWithFakeClock() {
        ManualDispatcher dispatcher;
        FullscreenMockPlaybackService service;
        PlaybackViewModel vm(&service, &dispatcher);
        FakeOverlayClock clock;
        vm.setOverlayClock(&clock);

        QCOMPARE(vm.overlayAutoHideMs(), 3000);
        QVERIFY(!vm.fullscreen());
        QVERIFY(vm.overlayVisible());
        QVERIFY(!vm.cursorHidden());

        vm.setFullscreen(true);
        QVERIFY(vm.fullscreen());
        QVERIFY(vm.overlayVisible());
        QVERIFY(!vm.cursorHidden());

        clock.steadyMs += 2999;
        vm.tickOverlayAutoHide();
        QVERIFY(vm.overlayVisible());
        QVERIFY(!vm.cursorHidden());

        clock.steadyMs += 1;
        vm.tickOverlayAutoHide();
        QVERIFY(!vm.overlayVisible());
        QVERIFY(vm.cursorHidden());

        vm.onUserActivity();
        QVERIFY(vm.overlayVisible());
        QVERIFY(!vm.cursorHidden());
    }

    void autoHidePausesOnPointerMenuFocusAndRestoresCursorOnFocusLoss() {
        ManualDispatcher dispatcher;
        FullscreenMockPlaybackService service;
        PlaybackViewModel vm(&service, &dispatcher);
        FakeOverlayClock clock;
        vm.setOverlayClock(&clock);
        vm.setOverlayAutoHideMs(1000);
        vm.setFullscreen(true);

        vm.setPointerOverControls(true);
        clock.steadyMs += 5000;
        vm.tickOverlayAutoHide();
        QVERIFY(vm.overlayVisible());
        vm.setPointerOverControls(false);

        vm.setMenuOrDialogOpen(true);
        clock.steadyMs += 5000;
        vm.tickOverlayAutoHide();
        QVERIFY(vm.overlayVisible());
        vm.setMenuOrDialogOpen(false);

        vm.setKeyboardFocusInOverlay(true);
        clock.steadyMs += 5000;
        vm.tickOverlayAutoHide();
        QVERIFY(vm.overlayVisible());
        vm.setKeyboardFocusInOverlay(false);

        clock.steadyMs += 1000;
        vm.tickOverlayAutoHide();
        QVERIFY(!vm.overlayVisible());
        QVERIFY(vm.cursorHidden());

        // Focus loss restores cursor and reveals overlay.
        vm.setWindowActive(false);
        QVERIFY(!vm.cursorHidden());
        QVERIFY(vm.overlayVisible());
    }

    void qmlFullscreenToggleTabFocusAndEscMenuHandling() {
        PlayerScreenHarness h;
        QVERIFY(h.init());
        FakeOverlayClock clock;
        h.viewModel.setOverlayClock(&clock);

        auto* controlBar = h.rootItem->findChild<QQuickItem*>(QStringLiteral("controlBar"));
        auto* stageMouseArea = h.rootItem->findChild<QQuickItem*>(QStringLiteral("stageMouseArea"));
        auto* fullscreenButton =
            h.rootItem->findChild<QQuickItem*>(QStringLiteral("fullscreenButton"));
        auto* speedMenu = h.rootItem->findChild<QObject*>(QStringLiteral("speedMenu"));
        QVERIFY(controlBar != nullptr);
        QVERIFY(stageMouseArea != nullptr);
        QVERIFY(fullscreenButton != nullptr);
        QVERIFY(speedMenu != nullptr);

        // F shortcut enters fullscreen and adjusts subtitle margin.
        QTest::mouseMove(&h.view, stageMouseArea->mapToScene(QPointF(50, 50)).toPoint());
        h.rootItem->forceActiveFocus();
        QTest::keyClick(&h.view, Qt::Key_F);
        QCoreApplication::processEvents();
        QVERIFY(h.viewModel.fullscreen());
        QVERIFY(!h.service.subtitleMargins.empty());
        QVERIFY(h.service.subtitleMargins.back() > 20);
        QVERIFY(!h.viewModel.pointerOverControls());
        QVERIFY(!h.viewModel.menuOrDialogOpen());
        QVERIFY(!h.viewModel.keyboardFocusInOverlay());
        QVERIFY(h.viewModel.windowActive());

        // Auto-hide drops subtitle margin back to resting margin.
        clock.steadyMs += 3000;
        h.viewModel.tickOverlayAutoHide();
        QCoreApplication::processEvents();
        QVERIFY(!h.viewModel.overlayVisible());
        QCOMPARE(h.service.subtitleMargins.back(), 12);

        // Tab reveals overlay and focuses playPauseButton, pausing auto-hide.
        QTest::keyClick(&h.view, Qt::Key_Tab);
        QCoreApplication::processEvents();
        QVERIFY(h.viewModel.overlayVisible());
        QVERIFY(h.viewModel.keyboardFocusInOverlay());
        clock.steadyMs += 5000;
        h.viewModel.tickOverlayAutoHide();
        QVERIFY(h.viewModel.overlayVisible());

        // Esc closes open menu before exiting fullscreen.
        QMetaObject::invokeMethod(speedMenu, "showMenu");
        QCoreApplication::processEvents();
        QVERIFY(speedMenu->property("open").toBool());
        QTest::keyClick(&h.view, Qt::Key_Escape);
        QCoreApplication::processEvents();
        QVERIFY(!speedMenu->property("open").toBool());
        QVERIFY(h.viewModel.fullscreen());

        // Second Esc exits fullscreen when no menu/dialog is open.
        QTest::keyClick(&h.view, Qt::Key_Escape);
        QCoreApplication::processEvents();
        QVERIFY(!h.viewModel.fullscreen());

        // Double-click on stage enters fullscreen; button exits it.
        QTest::mouseDClick(&h.view, Qt::LeftButton, Qt::NoModifier,
                           stageMouseArea->mapToScene(QPointF(50, 50)).toPoint());
        QCoreApplication::processEvents();
        QVERIFY(h.viewModel.fullscreen());

        QTest::mouseClick(&h.view, Qt::LeftButton, Qt::NoModifier,
                          fullscreenButton->mapToScene(QPointF(10, 10)).toPoint());
        QCoreApplication::processEvents();
        QVERIFY(!h.viewModel.fullscreen());
    }

    void reducedMotionZeroesOverlayTransitionDuration() {
        Theme theme;
        theme.setReducedMotionSetting(true);
        QCOMPARE(theme.motionNormalMs(), 0);
        QCOMPARE(theme.motionFastMs(), 0);
    }

    void userMarginComposesWithOverlayClearance() {
        PlayerScreenHarness h;
        QVERIFY(h.init());

        h.viewModel.setUserMarginPx(200);
        h.viewModel.setFullscreen(false);
        QCoreApplication::processEvents();

        QVERIFY(!h.viewModel.fullscreen());
        QCOMPARE(h.viewModel.subtitleBottomMarginPx(), 200);
    }
};

QTEST_MAIN(FullscreenTests)
#include "test_fullscreen.moc"
