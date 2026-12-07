#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"
#include "aurora/ui/bridge/Theme.hpp"
#include "aurora/ui/bridge/VideoSurface.hpp"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QRectF>
#include <QStringList>
#include <QtTest/QtTest>
#include <memory>

using namespace aurora::app::concurrency;
using namespace aurora::domain::playback;
using namespace aurora::ui::bridge;

namespace {

QStringList g_bindingLoopWarnings;

void captureQmlWarnings(QtMsgType /*type*/, const QMessageLogContext& /*ctx*/, const QString& msg) {
    if (msg.contains(QStringLiteral("Binding loop"), Qt::CaseInsensitive)) {
        g_bindingLoopWarnings.append(msg);
    }
}

QRectF sceneRect(const QQuickItem* item) {
    if (item == nullptr) {
        return {};
    }
    const QPointF topLeft = item->mapToScene(QPointF(0.0, 0.0));
    return QRectF(topLeft.x(), topLeft.y(), item->width(), item->height());
}

void verifyControlBounds(const QQuickItem* item, int winW, int winH) {
    QVERIFY(item != nullptr);
    QVERIFY(item->isVisible());
    const QRectF r = sceneRect(item);
    QVERIFY2(r.width() > 0.0 && r.height() > 0.0, qPrintable(item->objectName()));
    QVERIFY2(r.left() >= -0.5 && r.top() >= -0.5, qPrintable(item->objectName()));
    QVERIFY2(r.right() <= static_cast<qreal>(winW) + 0.5, qPrintable(item->objectName()));
    QVERIFY2(r.bottom() <= static_cast<qreal>(winH) + 0.5, qPrintable(item->objectName()));
}

} // namespace

class PlayerLayoutTest final : public QObject {
    Q_OBJECT

  private slots:
    void responsiveBreakpointsAudioOnlyAndNoBindingLoops() {
        g_bindingLoopWarnings.clear();
        QtMessageHandler prevHandler = qInstallMessageHandler(captureQmlWarnings);

        ManualDispatcher dispatcher;
        PlaybackViewModel vm(nullptr, &dispatcher);

        QQuickView view;
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(400, 600);

        QQmlComponent component(view.engine(),
                                QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/PlayerScreen.qml")));
        QVERIFY2(!component.isError(), qPrintable(component.errorString()));

        std::unique_ptr<QObject> rootObj(component.create(view.rootContext()));
        auto* rootItem = qobject_cast<QQuickItem*>(rootObj.get());
        QVERIFY(rootItem != nullptr);
        rootItem->setProperty("viewModel", QVariant::fromValue(&vm));
        view.setContent(QUrl(), &component, rootItem);
        view.show();
        rootItem->setSize(QSizeF(400, 600));
        QCoreApplication::processEvents();

        auto* openBtn = rootItem->findChild<QQuickItem*>(QStringLiteral("openFileButton"));
        auto* playBtn = rootItem->findChild<QQuickItem*>(QStringLiteral("playPauseButton"));
        auto* seekSlider = rootItem->findChild<QQuickItem*>(QStringLiteral("seekSlider"));
        auto* volSlider = rootItem->findChild<QQuickItem*>(QStringLiteral("volumeSlider"));
        auto* muteBtn = rootItem->findChild<QQuickItem*>(QStringLiteral("muteButton"));
        auto* overflowBtn = rootItem->findChild<QQuickItem*>(QStringLiteral("overflowButton"));
        auto* elapsedLbl = rootItem->findChild<QQuickItem*>(QStringLiteral("elapsedLabel"));
        auto* durationLbl = rootItem->findChild<QQuickItem*>(QStringLiteral("durationLabel"));
        auto* emptyState = rootItem->findChild<QQuickItem*>(QStringLiteral("emptyState"));
        auto* emptyOpenBtn = rootItem->findChild<QQuickItem*>(QStringLiteral("emptyOpenButton"));
        auto* audioView = rootItem->findChild<QQuickItem*>(QStringLiteral("audioOnlyView"));
        auto* videoSurface = rootItem->findChild<QQuickItem*>(QStringLiteral("videoSurface"));
        auto* sideToggle =
            rootItem->findChild<QQuickItem*>(QStringLiteral("sidePanelToggleButton"));
        auto* sideSlot = rootItem->findChild<QQuickItem*>(QStringLiteral("sidePanelSlot"));

        QVERIFY(openBtn && playBtn && seekSlider && volSlider && muteBtn && overflowBtn &&
                elapsedLbl && durationLbl && emptyState && emptyOpenBtn && audioView &&
                videoSurface && sideToggle && sideSlot);

        // 1. Compact (< 480 px): 400x600
        QCOMPARE(rootItem->property("breakpointName").toString(), QStringLiteral("compact"));
        verifyControlBounds(openBtn, 400, 600);
        verifyControlBounds(playBtn, 400, 600);
        verifyControlBounds(seekSlider, 400, 600);
        verifyControlBounds(overflowBtn, 400, 600);
        verifyControlBounds(emptyOpenBtn, 400, 600);
        QVERIFY(emptyState->isVisible());
        QVERIFY(!muteBtn->isVisible());
        QVERIFY(!elapsedLbl->isVisible());
        QVERIFY(!durationLbl->isVisible());
        QVERIFY(!volSlider->isVisible());
        QVERIFY(sceneRect(openBtn).right() <= sceneRect(playBtn).left() + 0.5);
        QVERIFY(sceneRect(playBtn).right() <= sceneRect(seekSlider).left() + 0.5);
        QVERIFY(sceneRect(seekSlider).right() <= sceneRect(overflowBtn).left() + 0.5);

        // 2. Medium (480..839 px): 640x500
        view.resize(640, 500);
        rootItem->setSize(QSizeF(640, 500));
        QCoreApplication::processEvents();
        QCOMPARE(rootItem->property("breakpointName").toString(), QStringLiteral("medium"));
        verifyControlBounds(openBtn, 640, 500);
        verifyControlBounds(playBtn, 640, 500);
        verifyControlBounds(elapsedLbl, 640, 500);
        verifyControlBounds(seekSlider, 640, 500);
        verifyControlBounds(durationLbl, 640, 500);
        verifyControlBounds(muteBtn, 640, 500);
        verifyControlBounds(overflowBtn, 640, 500);
        QVERIFY(!volSlider->isVisible());

        // 3. Expanded (>= 840 px): 1024x640
        view.resize(1024, 640);
        rootItem->setSize(QSizeF(1024, 640));
        QCoreApplication::processEvents();
        QCOMPARE(rootItem->property("breakpointName").toString(), QStringLiteral("expanded"));
        verifyControlBounds(openBtn, 1024, 640);
        verifyControlBounds(playBtn, 1024, 640);
        verifyControlBounds(elapsedLbl, 1024, 640);
        verifyControlBounds(seekSlider, 1024, 640);
        verifyControlBounds(durationLbl, 1024, 640);
        verifyControlBounds(muteBtn, 1024, 640);
        verifyControlBounds(volSlider, 1024, 640);
        verifyControlBounds(sideToggle, 1024, 640);
        QVERIFY(!overflowBtn->isVisible());

        rootItem->setProperty("sidePanelOpen", true);
        QTRY_VERIFY(sideSlot->width() > 0.0 && sideSlot->height() > 0.0);
        verifyControlBounds(sideSlot, 1024, 640);

        // 4. Audio-only presentation when no video stream is present
        vm.postStateUpdate(PlaybackState::Playing);
        dispatcher.pumpAll();
        vm.setMediaTitle(QStringLiteral("Track.flac"));
        vm.setHasVideo(false);
        QCoreApplication::processEvents();
        QVERIFY(!emptyState->isVisible());
        QVERIFY(!videoSurface->isVisible());
        QVERIFY(audioView->isVisible());

        qInstallMessageHandler(prevHandler);
        QVERIFY2(g_bindingLoopWarnings.isEmpty(),
                 qPrintable(g_bindingLoopWarnings.join(QStringLiteral("\n"))));
    }
};

QTEST_MAIN(PlayerLayoutTest)
#include "test_player_layout.moc"
