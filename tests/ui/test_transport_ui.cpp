#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickView>
#include <QTest>
#include <QtTest/QtTest>
#include <chrono>
#include <memory>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::concurrency;
using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::ui::bridge;

namespace {

class MockPlaybackService final : public IPlaybackService {
  public:
    PlaybackState currentState{PlaybackState::Playing};
    PlaybackPosition currentPosition{
        .position = std::chrono::milliseconds{10000},
        .duration = std::chrono::milliseconds{100000},
    };
    PlaybackCapabilities currentCaps{PlaybackCapability::Seek | PlaybackCapability::Speed |
                                     PlaybackCapability::PitchCorrection};
    std::vector<TrackInfo> currentTracks{};

    std::vector<PlaybackSeekTarget> seeks{};
    std::vector<double> speeds{};
    int playCount{0};
    int pauseCount{0};
    int previousCount{0};
    int nextCount{0};
    AbLoopModel abLoop{};
    PlaybackPosition lastPos{};

    void open(const PlaybackOpenRequest& /*request*/, CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void play(CompletionCallback onDone) override {
        ++playCount;
        currentState = PlaybackState::Playing;
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void pause(CompletionCallback onDone) override {
        ++pauseCount;
        currentState = PlaybackState::Paused;
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void stop(CompletionCallback onDone) override {
        currentState = PlaybackState::Idle;
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void seek(const PlaybackSeekTarget& target, CompletionCallback onDone) override {
        seeks.push_back(target);
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    Result<void> setVolume(double /*volume01*/) override {
        return Result<void>::ok();
    }
    Result<void> setMute(bool /*muted*/) override {
        return Result<void>::ok();
    }
    Result<void> setSpeed(double speed) override {
        speeds.push_back(speed);
        return Result<void>::ok();
    }
    Result<void> selectTrack(TrackKind /*kind*/, std::optional<std::int64_t> /*trackId*/) override {
        return Result<void>::ok();
    }
    void addExternalSubtitle(const MediaLocator& /*subtitleLocator*/, bool /*selectNow*/,
                             CompletionCallback onDone) override {
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    Result<void> removeExternalSubtitle(std::int64_t /*trackId*/) override {
        return Result<void>::ok();
    }
    Result<std::uint64_t> enqueue(MediaItem /*item*/) override {
        return Result<std::uint64_t>::ok(1);
    }
    Result<void> removeFromQueue(std::size_t /*index*/) override {
        return Result<void>::ok();
    }
    void next(CompletionCallback onDone) override {
        ++nextCount;
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    void previous(CompletionCallback onDone) override {
        ++previousCount;
        if (onDone) {
            onDone(Result<void>::ok());
        }
    }
    PlaybackState state() const noexcept override {
        return currentState;
    }
    Result<void> setAbLoopA() override {
        return abLoop.setA(lastPos.position, lastPos.duration);
    }
    Result<void> setAbLoopB() override {
        return abLoop.setB(lastPos.position, lastPos.duration);
    }
    Result<void> cycleAbLoop() override {
        return abLoop.cycle(lastPos.position, lastPos.duration);
    }
    void clearAbLoop() override {
        abLoop.clear();
    }
    AbLoopState abLoopState() const override {
        return abLoop.state();
    }
    PlaybackPosition position() const noexcept override {
        return currentPosition;
    }
    PlaybackCapabilities capabilities() const noexcept override {
        return currentCaps;
    }
    std::vector<TrackInfo> tracks() const override {
        return currentTracks;
    }
};

struct ScreenHarness {
    ManualDispatcher dispatcher{};
    MockPlaybackService service{};
    PlaybackViewModel vm{&service, &dispatcher};
    QQuickView view{};
    std::unique_ptr<QObject> rootObj{};
    QQuickItem* rootItem{nullptr};

    void init(int width = 1000, int height = 700) {
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(width, height);

        QQmlComponent component(view.engine(),
                                QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/PlayerScreen.qml")));
        QVERIFY2(!component.isError(), qPrintable(component.errorString()));

        rootObj.reset(component.create(view.rootContext()));
        rootItem = qobject_cast<QQuickItem*>(rootObj.get());
        QVERIFY(rootItem != nullptr);
        rootItem->setProperty("viewModel", QVariant::fromValue(&vm));
        view.setContent(QUrl(), &component, rootItem);
        view.show();
        rootItem->setSize(QSizeF(width, height));

        vm.postStateUpdate(PlaybackState::Playing);
        vm.postPositionUpdate(PlaybackPosition{
            .position = std::chrono::milliseconds{10000},
            .duration = std::chrono::milliseconds{100000},
        });
        QCoreApplication::processEvents();
    }
};

} // namespace

class TransportUiTest final : public QObject {
    Q_OBJECT

  private slots:
    void clickToSeekAndDragThrottling() {
        ScreenHarness h;
        h.init();

        auto* seekSlider = h.rootItem->findChild<QQuickItem*>(QStringLiteral("seekSlider"));
        QVERIFY(seekSlider != nullptr);
        QVERIFY(seekSlider->isEnabled());

        // Click near 50% of seekSlider width.
        const QPointF center =
            seekSlider->mapToScene(QPointF(seekSlider->width() * 0.5, seekSlider->height() * 0.5));
        QTest::mouseClick(&h.view, Qt::LeftButton, Qt::NoModifier, center.toPoint());
        QCoreApplication::processEvents();

        QVERIFY(!h.service.seeks.empty());
        const auto clickSeekMs = h.service.seeks.back().offset.count();
        QVERIFY2(clickSeekMs >= 40000 && clickSeekMs <= 60000,
                 qPrintable(QString::number(clickSeekMs)));
        QVERIFY(h.vm.lastControlLatencyMs() < 100.0);

        // Drag scrub suppresses engine position jitter and commits on endScrub.
        h.service.seeks.clear();
        h.vm.beginScrub(0.20);
        QVERIFY(h.vm.scrubbing());
        h.vm.updateScrub(0.60);
        h.vm.updateScrub(0.70);
        h.vm.updateScrub(0.75);
        // Engine jitter arrives while dragging — must be suppressed.
        h.vm.postPositionUpdate(PlaybackPosition{
            .position = std::chrono::milliseconds{12000},
            .duration = std::chrono::milliseconds{100000},
        });
        QCoreApplication::processEvents();
        QCOMPARE(h.vm.primaryTimeText(), QStringLiteral("01:15"));

        h.vm.endScrub(0.80);
        QVERIFY(!h.vm.scrubbing());
        QVERIFY(!h.service.seeks.empty());
        QCOMPARE(h.service.seeks.back().offset.count(), 80000);
        QVERIFY(h.vm.lastControlLatencyMs() < 100.0);
    }

    void keyboardSeekingAndSkipIntervalsWithExactSeek() {
        ScreenHarness h;
        h.init();

        h.vm.setSkipForwardSeconds(15);
        h.vm.setSkipBackwardSeconds(20);
        h.vm.setExactSeek(true);
        QCoreApplication::processEvents();

        auto* seekSlider = h.rootItem->findChild<QQuickItem*>(QStringLiteral("seekSlider"));
        QVERIFY(seekSlider != nullptr);
        seekSlider->forceActiveFocus();
        QTest::keyClick(&h.view, Qt::Key_Right);
        QCoreApplication::processEvents();

        QVERIFY(!h.service.seeks.empty());
        QCOMPARE(h.service.seeks.back().relative, false);
        QCOMPARE(h.service.seeks.back().exact, true);
        QCOMPARE(h.service.seeks.back().offset.count(), 25000);

        auto* skipFwd = h.rootItem->findChild<QQuickItem*>(QStringLiteral("skipForwardButton"));
        auto* skipBack = h.rootItem->findChild<QQuickItem*>(QStringLiteral("skipBackButton"));
        QVERIFY(skipFwd != nullptr && skipBack != nullptr);

        QMetaObject::invokeMethod(skipFwd, "clicked");
        QCOMPARE(h.service.seeks.back().relative, true);
        QCOMPARE(h.service.seeks.back().exact, true);
        QCOMPARE(h.service.seeks.back().offset.count(), 15000);

        QMetaObject::invokeMethod(skipBack, "clicked");
        QCOMPARE(h.service.seeks.back().relative, true);
        QCOMPARE(h.service.seeks.back().exact, true);
        QCOMPARE(h.service.seeks.back().offset.count(), -20000);
        QVERIFY(h.vm.lastControlLatencyMs() < 100.0);
    }

    void customSpeedValidationAndTransportButtons() {
        ScreenHarness h;
        h.init();

        QVERIFY(!h.vm.setCustomSpeed(0.10));
        QVERIFY(!h.vm.setCustomSpeed(4.50));
        QVERIFY(h.service.speeds.empty());

        QVERIFY(h.vm.setCustomSpeed(1.75));
        QCOMPARE(h.service.speeds.size(), std::size_t{1});
        QCOMPARE(h.service.speeds.back(), 1.75);

        auto* speedBtn = h.rootItem->findChild<QQuickItem*>(QStringLiteral("speedButton"));
        auto* speedMenu = h.rootItem->findChild<QQuickItem*>(QStringLiteral("speedMenu"));
        auto* customInput = h.rootItem->findChild<QQuickItem*>(QStringLiteral("customSpeedInput"));
        auto* applyBtn =
            h.rootItem->findChild<QQuickItem*>(QStringLiteral("applyCustomSpeedButton"));
        auto* errorLbl =
            h.rootItem->findChild<QQuickItem*>(QStringLiteral("customSpeedErrorLabel"));
        QVERIFY(speedBtn && speedMenu && customInput && applyBtn && errorLbl);

        QMetaObject::invokeMethod(speedBtn, "clicked");
        QCoreApplication::processEvents();
        QVERIFY(speedMenu->property("open").toBool());

        customInput->setProperty("text", QStringLiteral("9.0"));
        QMetaObject::invokeMethod(applyBtn, "clicked");
        QCoreApplication::processEvents();
        QVERIFY(errorLbl->isVisible());

        customInput->setProperty("text", QStringLiteral("2.25"));
        QMetaObject::invokeMethod(applyBtn, "clicked");
        QCoreApplication::processEvents();
        QCOMPARE(h.service.speeds.back(), 2.25);
        QVERIFY(!speedMenu->property("open").toBool());

        auto* prevBtn = h.rootItem->findChild<QQuickItem*>(QStringLiteral("previousButton"));
        auto* nextBtn = h.rootItem->findChild<QQuickItem*>(QStringLiteral("nextButton"));
        auto* playPauseBtn = h.rootItem->findChild<QQuickItem*>(QStringLiteral("playPauseButton"));
        QVERIFY(prevBtn && nextBtn && playPauseBtn);

        QCOMPARE(playPauseBtn->property("accessibleName").toString(), QStringLiteral("Pause"));
        QMetaObject::invokeMethod(playPauseBtn, "clicked");
        QCOMPARE(h.service.pauseCount, 1);

        QMetaObject::invokeMethod(prevBtn, "clicked");
        QMetaObject::invokeMethod(nextBtn, "clicked");
        QCOMPARE(h.service.previousCount, 1);
        QCOMPARE(h.service.nextCount, 1);
    }

    void remainingTimeLongDurationsAndLiveMedia() {
        ScreenHarness h;
        h.init();

        auto* timeToggle = h.rootItem->findChild<QQuickItem*>(QStringLiteral("timeToggleButton"));
        auto* elapsedLbl = h.rootItem->findChild<QQuickItem*>(QStringLiteral("elapsedLabel"));
        auto* durationLbl = h.rootItem->findChild<QQuickItem*>(QStringLiteral("durationLabel"));
        QVERIFY(timeToggle && elapsedLbl && durationLbl);

        QCOMPARE(elapsedLbl->property("text").toString(), QStringLiteral("00:10"));
        QCOMPARE(durationLbl->property("text").toString(), QStringLiteral("01:40"));

        timeToggle->forceActiveFocus();
        QTest::keyClick(&h.view, Qt::Key_Space);
        QCoreApplication::processEvents();
        QCOMPARE(elapsedLbl->property("text").toString(), QStringLiteral("-01:30"));

        // Long duration (> 1 hour)
        h.vm.postPositionUpdate(PlaybackPosition{
            .position = std::chrono::milliseconds{3661000},
            .duration = std::chrono::milliseconds{7506000},
        });
        QCoreApplication::processEvents();
        QCOMPARE(durationLbl->property("text").toString(), QStringLiteral("2:05:06"));

        // Unknown duration -> "Live"
        h.vm.postPositionUpdate(PlaybackPosition{
            .position = std::chrono::milliseconds{45000},
            .duration = std::nullopt,
        });
        QCoreApplication::processEvents();
        QCOMPARE(durationLbl->property("text").toString(), QStringLiteral("Live"));
    }

    void capabilityDisabledControlsShowExplanatoryTooltips() {
        ScreenHarness h;
        h.init();

        const PlaybackCapabilities caps(PlaybackCapability::PitchCorrection);
        h.vm.postCapabilitiesUpdate(caps);
        QCoreApplication::processEvents();

        auto* seekSlider = h.rootItem->findChild<QQuickItem*>(QStringLiteral("seekSlider"));
        auto* skipFwd = h.rootItem->findChild<QQuickItem*>(QStringLiteral("skipForwardButton"));
        auto* skipBack = h.rootItem->findChild<QQuickItem*>(QStringLiteral("skipBackButton"));
        auto* speedBtn = h.rootItem->findChild<QQuickItem*>(QStringLiteral("speedButton"));
        QVERIFY(seekSlider && skipFwd && skipBack && speedBtn);

        QVERIFY(!seekSlider->isEnabled());
        QVERIFY(!skipFwd->isEnabled());
        QVERIFY(!skipBack->isEnabled());
        QVERIFY(!speedBtn->isEnabled());

        QVERIFY(!skipFwd->property("tooltipText").toString().isEmpty());
        QVERIFY(!speedBtn->property("tooltipText").toString().isEmpty());
    }

    void rtlMirroringReversesSliderDirection() {
        ScreenHarness h;
        h.init();

        auto* seekSlider = h.rootItem->findChild<QQuickItem*>(QStringLiteral("seekSlider"));
        QVERIFY(seekSlider != nullptr);

        QQmlProperty layoutMirrorProp(seekSlider, QStringLiteral("LayoutMirroring.enabled"),
                                      qmlContext(seekSlider));
        QVERIFY(layoutMirrorProp.write(true));
        QCoreApplication::processEvents();

        // In RTL, Right arrow moves backward and Left arrow moves forward.
        h.service.seeks.clear();
        seekSlider->forceActiveFocus();
        QTest::keyClick(&h.view, Qt::Key_Left);
        QCoreApplication::processEvents();

        QVERIFY(!h.service.seeks.empty());
        QCOMPARE(h.service.seeks.back().offset.count(), 20000);
    }

    void abLoopControlsUpdateBadgeAndCycle() {
        ScreenHarness h;
        h.init();

        h.vm.postStateUpdate(PlaybackState::Playing);
        const auto posA = PlaybackPosition::create(std::chrono::milliseconds{2000},
                                                   std::chrono::milliseconds{10000});
        h.service.lastPos = posA;
        h.vm.postPositionUpdate(posA);
        QCoreApplication::processEvents();

        auto* abBtn = h.rootItem->findChild<QQuickItem*>(QStringLiteral("abLoopButton"));
        auto* abBadge = h.rootItem->findChild<QQuickItem*>(QStringLiteral("abLoopBadge"));
        QVERIFY(abBtn != nullptr);
        QVERIFY(abBadge != nullptr);
        QVERIFY(!abBadge->isVisible());

        h.vm.setAbLoopA();
        QVERIFY(h.vm.abLoopHasA());
        QVERIFY(!h.vm.abLoopActive());
        QCoreApplication::processEvents();
        QVERIFY(abBadge->isVisible());

        const auto posB = PlaybackPosition::create(std::chrono::milliseconds{5000},
                                                   std::chrono::milliseconds{10000});
        h.service.lastPos = posB;
        h.vm.postPositionUpdate(posB);
        h.vm.setAbLoopB();
        QVERIFY(h.vm.abLoopActive());
        QVERIFY(h.vm.abLoopBadgeText().contains(QStringLiteral("A-B:")));

        h.vm.clearAbLoop();
        QVERIFY(!h.vm.abLoopHasA());
        QVERIFY(!h.vm.abLoopActive());
        QCoreApplication::processEvents();
        QVERIFY(!abBadge->isVisible());
    }
};

QTEST_MAIN(TransportUiTest)
#include "test_transport_ui.moc"
