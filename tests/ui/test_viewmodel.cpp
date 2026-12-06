// clang-format off
#include "support/MockEngine.hpp"
// clang-format on

#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/ui/bridge/AppViewModel.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"

#include <QSignalSpy>
#include <QtTest/QtTest>
#include <chrono>

using namespace aurora::app::concurrency;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::playback;
using namespace aurora::tests::playback;
using namespace aurora::ui::bridge;
using namespace std::chrono_literals;

namespace {

class EngineToVmListener final : public IEngineEventListener {
  public:
    explicit EngineToVmListener(PlaybackViewModel& vm) : vm_(vm) {}

    void onEngineEvent(const EngineEvent& event) override {
        if (const auto* sc = std::get_if<events::StateChanged>(&event)) {
            vm_.postStateUpdate(sc->current);
        } else if (const auto* pc = std::get_if<events::PositionChanged>(&event)) {
            vm_.postPositionUpdate(pc->position);
        } else if (const auto* err = std::get_if<events::Error>(&event)) {
            vm_.postErrorUpdate(err->error.error);
        }
    }

  private:
    PlaybackViewModel& vm_;
};

} // namespace

class ViewModelBridgeTest final : public QObject {
    Q_OBJECT

  private slots:
    void mockEngineEventsUpdateViewModelProperties() {
        ManualDispatcher dispatcher;
        MockEngine engine;
        PlaybackViewModel vm(nullptr, &dispatcher);
        EngineToVmListener listener(vm);
        engine.subscribe(&listener);

        QSignalSpy stateSpy(&vm, &PlaybackViewModel::playbackStateChanged);
        QSignalSpy posSpy(&vm, &PlaybackViewModel::positionMsChanged);

        QCOMPARE(vm.playbackState(), QStringLiteral("Idle"));

        QVERIFY(engine.load(MediaLocator::fromLocalPath("/synthetic/clip.mkv").value()).isOk());
        engine.completeLoad();
        engine.pumpEvents();
        dispatcher.pumpAll();

        QCOMPARE(vm.playbackState(), QStringLiteral("Playing"));
        QVERIFY(stateSpy.count() >= 2);

        engine.advancePlayback(2500ms);
        engine.pumpEvents();
        dispatcher.pumpAll();

        QCOMPARE(vm.positionMs(), 2500);
        QVERIFY(posSpy.count() >= 1);

        engine.shutdown();
    }
};

QTEST_MAIN(ViewModelBridgeTest)
#include "test_viewmodel.moc"
