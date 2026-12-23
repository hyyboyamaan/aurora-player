#include "aurora/domain/media/MediaItem.hpp"
#include "aurora/domain/media/MediaLocator.hpp"
#include "aurora/ui/bridge/QueueListModel.hpp"

#include <QElapsedTimer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest/QtTest>
#include <vector>

using namespace aurora::domain::media;
using namespace aurora::ui::bridge;

class QueueUiTests final : public QObject {
    Q_OBJECT

  private slots:
    void granularRowSignalsReorderSelectionAndM3uRoundTrip() {
        QueueListModel model;
        QSignalSpy resetSpy(&model, &QAbstractItemModel::modelReset);
        QSignalSpy insertSpy(&model, &QAbstractItemModel::rowsInserted);
        QSignalSpy moveSpy(&model, &QAbstractItemModel::rowsMoved);
        QSignalSpy removeSpy(&model, &QAbstractItemModel::rowsRemoved);

        model.enqueueLocalPath(QStringLiteral("/m/one.mp4"), QStringLiteral("One"));
        model.enqueueLocalPath(QStringLiteral("/m/two.mp4"), QStringLiteral("Two"));
        model.enqueueLocalPath(QStringLiteral("/m/three.mp4"), QStringLiteral("Three"));
        QCOMPARE(model.count(), 3);
        QCOMPARE(insertSpy.count(), 3);
        QCOMPARE(resetSpy.count(), 0);

        QVERIFY(model.activateAt(1));
        QCOMPARE(model.currentIndex(), 1);

        // Moving row 1 -> 0 updates currentIndex to 0 without full reset.
        QVERIFY(model.moveRow(1, 0));
        QCOMPARE(moveSpy.count(), 1);
        QCOMPARE(resetSpy.count(), 0);
        QCOMPARE(model.currentIndex(), 0);
        QCOMPARE(model.data(model.index(0, 0), QueueListModel::TitleRole).toString(),
                 QStringLiteral("Two"));

        // Removing row 1 leaves currentIndex at 0.
        QVERIFY(model.removeAt(1));
        QCOMPARE(removeSpy.count(), 1);
        QCOMPARE(resetSpy.count(), 0);
        QCOMPARE(model.currentIndex(), 0);

        model.toggleShuffle();
        QVERIFY(model.shuffleEnabled());
        model.cycleRepeatMode();
        QCOMPARE(model.repeatMode(), QStringLiteral("One"));
        model.cycleRepeatMode();
        QCOMPARE(model.repeatMode(), QStringLiteral("All"));

        const QString m3u = model.exportToM3u();
        QVERIFY(m3u.contains(QStringLiteral("#EXTM3U")));
        QVERIFY(m3u.contains(QStringLiteral("/m/two.mp4")));

        QueueListModel imported;
        QCOMPARE(imported.importFromM3u(m3u), 2);
        QCOMPARE(imported.count(), 2);
    }

    void tenThousandItemQueueStaysResponsive() {
        QueueListModel model;
        std::vector<MediaItem> batch;
        batch.reserve(10000);
        for (int i = 0; i < 10000; ++i) {
            auto loc = MediaLocator::fromLocalPath("/m/item_" + std::to_string(i) + ".mp4");
            QVERIFY(loc.isOk());
            auto item = MediaItem::create("id-" + std::to_string(i), std::move(loc.value()),
                                          "Track " + std::to_string(i));
            QVERIFY(item.isOk());
            batch.push_back(std::move(item.value()));
        }

        QElapsedTimer timer;
        timer.start();
        model.appendItems(std::move(batch));
        const qint64 elapsedMs = timer.elapsed();
        QCOMPARE(model.count(), 10000);
        QVERIFY2(elapsedMs < 2000,
                 qPrintable(QStringLiteral("10k insert took %1 ms").arg(elapsedMs)));

        QQuickView view;
        view.resize(400, 600);
        QQmlComponent component(view.engine(),
                                QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/AuroraQueuePanel.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));
        QObject* obj = component.createWithInitialProperties({
            {QStringLiteral("queueModel"), QVariant::fromValue(&model)},
        });
        auto* item = qobject_cast<QQuickItem*>(obj);
        QVERIFY(item != nullptr);
        view.setContent(QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/AuroraQueuePanel.qml")),
                        &component, item);
        view.show();
        QCoreApplication::processEvents();
    }
};

QTEST_MAIN(QueueUiTests)
#include "test_queue_ui.moc"
