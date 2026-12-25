#include "aurora/ui/bridge/GestureArbiter.hpp"

#include <QSignalSpy>
#include <QtTest>

class GestureArbiterTest : public QObject {
    Q_OBJECT

  private slots:
    void horizontalSeekAndDeadZone() {
        aurora::ui::bridge::GestureArbiter arbiter;
        arbiter.setViewportSize(1000.0, 500.0);
        arbiter.setEdgeDeadZonePx(28.0);

        // Edge dead-zone must reject system-back swipe area.
        QVERIFY(!arbiter.beginDrag(10.0, 250.0, 1));
        // Multi-touch must reject single-finger drag.
        QVERIFY(!arbiter.beginDrag(500.0, 250.0, 2));

        QSignalSpy seekSpy(&arbiter, &aurora::ui::bridge::GestureArbiter::seekRequested);
        QVERIFY(arbiter.beginDrag(400.0, 250.0, 1));
        QCOMPARE(arbiter.updateDrag(500.0, 252.0), QStringLiteral("seek"));
        QCOMPARE(seekSpy.count(), 1);
        QVERIFY(arbiter.hudVisible());
        arbiter.endDrag();
        QVERIFY(!arbiter.hudVisible());
    }

    void volumeBrightnessAndConflicts() {
        aurora::ui::bridge::GestureArbiter arbiter;
        arbiter.setViewportSize(1000.0, 500.0);

        QSignalSpy volSpy(&arbiter, &aurora::ui::bridge::GestureArbiter::volumeRequested);
        QVERIFY(arbiter.beginDrag(800.0, 300.0, 1));
        QCOMPARE(arbiter.updateDrag(802.0, 220.0), QStringLiteral("volume"));
        QCOMPARE(volSpy.count(), 1);
        arbiter.endDrag();

        QSignalSpy brightSpy(&arbiter, &aurora::ui::bridge::GestureArbiter::brightnessRequested);
        QVERIFY(arbiter.beginDrag(200.0, 300.0, 1));
        QCOMPARE(arbiter.updateDrag(201.0, 220.0), QStringLiteral("brightness"));
        QCOMPARE(brightSpy.count(), 1);

        // Conflict with list scroll or pinch-zoom cancels active drag.
        arbiter.setConflictActive(true, false);
        QCOMPARE(arbiter.activeGesture(), QStringLiteral("none"));
        QVERIFY(!arbiter.beginDrag(500.0, 250.0, 1));
    }

    void doubleTapLongPressAndToggles() {
        aurora::ui::bridge::GestureArbiter arbiter;
        arbiter.setViewportSize(1000.0, 500.0);

        QCOMPARE(arbiter.handleDoubleTap(200.0), QStringLiteral("skip_back"));
        QCOMPARE(arbiter.handleDoubleTap(800.0), QStringLiteral("skip_forward"));
        arbiter.setDoubleTapEnabled(false);
        QCOMPARE(arbiter.handleDoubleTap(800.0), QStringLiteral("none"));

        QVERIFY(arbiter.beginLongPress());
        QVERIFY(arbiter.hudVisible());
        arbiter.endLongPress();
        QVERIFY(!arbiter.hudVisible());
    }
};

QTEST_MAIN(GestureArbiterTest)
#include "test_gesture_arbiter.moc"
