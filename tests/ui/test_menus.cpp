#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"
#include "aurora/ui/bridge/ShortcutController.hpp"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest/QtTest>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::concurrency;
using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::ui::bridge;

namespace {

class MenusMockPlaybackService final : public IPlaybackService {
  public:
    std::vector<TrackInfo> currentTracks{
        TrackInfo{.id = 1,
                  .kind = TrackKind::Audio,
                  .language = "en",
                  .title = "English",
                  .isDefault = true,
                  .isSelected = true},
        TrackInfo{.id = 2,
                  .kind = TrackKind::Audio,
                  .language = "ja",
                  .title = "Japanese",
                  .isDefault = false,
                  .isSelected = false},
        TrackInfo{.id = 10,
                  .kind = TrackKind::Subtitle,
                  .language = "en",
                  .title = "English",
                  .isDefault = true,
                  .isSelected = true},
    };
    std::vector<std::pair<TrackKind, std::optional<std::int64_t>>> selections{};
    std::vector<std::int64_t> delayDeltas{};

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
    Result<void> selectTrack(TrackKind kind, std::optional<std::int64_t> trackId) override {
        selections.emplace_back(kind, trackId);
        return Result<void>::ok();
    }
    Result<void> adjustSubDelay(std::chrono::milliseconds delta) override {
        delayDeltas.push_back(delta.count());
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
        return currentTracks;
    }
};

} // namespace

class MenusTests final : public QObject {
    Q_OBJECT

  private slots:
    void trackMenusDelayAndContextMenuUpdateEngineAndDismissOnEsc() {
        ManualDispatcher dispatcher;
        MenusMockPlaybackService service;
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

        QCOMPARE(vm.audioTracks().size(), 2);
        QCOMPARE(vm.subtitleTracks().size(), 1);

        // Select audio track 2 and subtitle Off (-1).
        vm.selectAudioTrack(2);
        vm.selectSubtitleTrack(-1);
        QCOMPARE(service.selections.size(), std::size_t{2});
        QVERIFY(service.selections[0].first == TrackKind::Audio);
        QCOMPARE(service.selections[0].second, std::optional<std::int64_t>{2});
        QVERIFY(service.selections[1].first == TrackKind::Subtitle);
        QCOMPARE(service.selections[1].second, std::nullopt);

        // Mid-playback track list change updates ViewModel list.
        service.currentTracks.push_back(TrackInfo{.id = 11,
                                                  .kind = TrackKind::Subtitle,
                                                  .language = "es",
                                                  .title = "Spanish",
                                                  .isDefault = false,
                                                  .isSelected = false});
        vm.postTracksUpdate(service.currentTracks);
        QCOMPARE(vm.subtitleTracks().size(), 2);

        // Right-click on stage opens videoContextMenu, Esc closes it.
        auto* stageMouseArea = rootItem->findChild<QQuickItem*>(QStringLiteral("stageMouseArea"));
        auto* contextMenu = rootItem->findChild<QObject*>(QStringLiteral("videoContextMenu"));
        QVERIFY(stageMouseArea != nullptr);
        QVERIFY(contextMenu != nullptr);

        QTest::mouseClick(&view, Qt::RightButton, Qt::NoModifier,
                          stageMouseArea->mapToScene(QPointF(50, 50)).toPoint());
        QCoreApplication::processEvents();
        QVERIFY(contextMenu->property("open").toBool());

        QTest::keyClick(&view, Qt::Key_Escape);
        QCoreApplication::processEvents();
        QVERIFY(!contextMenu->property("open").toBool());

        // Slice 183: Opening Subtitles while Speed is open closes Speed; backdrop click dismisses.
        auto* speedButton = rootItem->findChild<QQuickItem*>(QStringLiteral("speedButton"));
        auto* subButton = rootItem->findChild<QQuickItem*>(QStringLiteral("subtitleTracksButton"));
        auto* speedMenu = rootItem->findChild<QObject*>(QStringLiteral("speedMenu"));
        auto* subMenu = rootItem->findChild<QObject*>(QStringLiteral("subtitleTrackMenu"));
        auto* backdrop = rootItem->findChild<QQuickItem*>(QStringLiteral("menuDismissBackdrop"));
        QVERIFY(speedButton != nullptr);
        QVERIFY(subButton != nullptr);
        QVERIFY(speedMenu != nullptr);
        QVERIFY(subMenu != nullptr);
        QVERIFY(backdrop != nullptr);

        QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier,
                          speedButton->mapToScene(QPointF(10, 10)).toPoint());
        QCoreApplication::processEvents();
        QVERIFY(speedMenu->property("open").toBool());
        QVERIFY(!subMenu->property("open").toBool());

        QMetaObject::invokeMethod(subButton, "clicked");
        QCoreApplication::processEvents();
        QVERIFY(!speedMenu->property("open").toBool());
        QVERIFY(subMenu->property("open").toBool());
        QVERIFY(backdrop->isVisible());

        QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, QPoint(20, 20));
        QCoreApplication::processEvents();
        QVERIFY(!subMenu->property("open").toBool());
        QVERIFY(!backdrop->isVisible());
    }
};

QTEST_MAIN(MenusTests)
#include "test_menus.moc"
