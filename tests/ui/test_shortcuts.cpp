#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/ISettingsStore.hpp"
#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/ActionRegistry.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"
#include "aurora/ui/bridge/ShortcutController.hpp"

#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest/QtTest>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::concurrency;
using namespace aurora::app::playback;
using namespace aurora::domain::errors;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::ui::bridge;

namespace {

class InMemorySettingsStore final : public ISettingsStore {
  public:
    std::map<std::string, SettingValue, std::less<>> values{};

    Result<std::optional<SettingValue>> get(std::string_view key) const override {
        const auto it = values.find(key);
        if (it == values.end()) {
            return Result<std::optional<SettingValue>>::ok(std::nullopt);
        }
        return Result<std::optional<SettingValue>>::ok(it->second);
    }

    Result<void> set(std::string_view key, const SettingValue& value) override {
        values.insert_or_assign(std::string(key), value);
        return Result<void>::ok();
    }

    Result<void> remove(std::string_view key) override {
        values.erase(std::string(key));
        return Result<void>::ok();
    }

    [[nodiscard]] bool contains(std::string_view key) const override {
        return values.find(key) != values.end();
    }
};

class MockPlaybackService final : public IPlaybackService {
  public:
    PlaybackState currentState{PlaybackState::Playing};
    std::vector<PlaybackSeekTarget> seeks{};
    std::vector<double> volumes{};
    std::vector<bool> mutes{};
    std::vector<double> speeds{};
    std::vector<std::pair<TrackKind, std::optional<std::int64_t>>> trackSelections{};
    std::vector<std::int64_t> subDelayDeltas{};
    int playCount{0};
    int pauseCount{0};
    int nextCount{0};
    int previousCount{0};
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
                  .isSelected = false},
        TrackInfo{.id = 11,
                  .kind = TrackKind::Subtitle,
                  .language = "es",
                  .title = "Spanish",
                  .isDefault = false,
                  .isSelected = false},
    };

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
    Result<void> setVolume(double volume01) override {
        volumes.push_back(volume01);
        return Result<void>::ok();
    }
    Result<void> setMute(bool muted) override {
        mutes.push_back(muted);
        return Result<void>::ok();
    }
    Result<void> setSpeed(double speed) override {
        speeds.push_back(speed);
        return Result<void>::ok();
    }
    Result<void> selectTrack(TrackKind kind, std::optional<std::int64_t> trackId) override {
        trackSelections.emplace_back(kind, trackId);
        return Result<void>::ok();
    }
    Result<void> adjustSubDelay(std::chrono::milliseconds delta) override {
        subDelayDeltas.push_back(delta.count());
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
    PlaybackPosition position() const noexcept override {
        return {};
    }
    PlaybackCapabilities capabilities() const noexcept override {
        return PlaybackCapabilities(PlaybackCapability::Seek | PlaybackCapability::Speed);
    }
    std::vector<TrackInfo> tracks() const override {
        return currentTracks;
    }
};

} // namespace

class ShortcutsTest final : public QObject {
    Q_OBJECT

  private slots:
    void registryDefaultsAndGeneratedDocsMatch() {
        ActionRegistry registry;
        QCOMPARE(registry.actions().size(), std::size_t{26});
        QCOMPARE(QString::fromStdString(registry.primaryShortcut("playback.play_pause")),
                 QStringLiteral("Space"));

        const QString docPath =
            QStringLiteral(AURORA_SOURCE_DIR) + QStringLiteral("/docs/user/SHORTCUTS.md");
        QFile docFile(docPath);
        QVERIFY2(docFile.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(docPath));
        QString actualDoc = QString::fromUtf8(docFile.readAll());
        actualDoc.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        const QString expectedDoc = QString::fromStdString(registry.generateShortcutsMarkdown());
        QCOMPARE(actualDoc, expectedDoc);
    }

    void dispatchAllDefaultsAndModifiersAndNonUsLayout() {
        ManualDispatcher dispatcher;
        MockPlaybackService service;
        PlaybackViewModel vm(&service, &dispatcher);
        vm.postStateUpdate(PlaybackState::Playing);
        ShortcutController sc(&vm);

        QVERIFY(sc.dispatchKeyEvent(Qt::Key_Space, Qt::NoModifier, false));
        QCOMPARE(service.pauseCount, 1);

        QVERIFY(sc.dispatchKeyEvent(Qt::Key_Left, Qt::NoModifier, false));
        QCOMPARE(service.seeks.back().offset.count(), -10000);
        QVERIFY(sc.dispatchKeyEvent(Qt::Key_Right, Qt::ShiftModifier, false));
        QCOMPARE(service.seeks.back().offset.count(), 5000);
        QVERIFY(sc.dispatchKeyEvent(Qt::Key_Left, Qt::ControlModifier, false));
        QCOMPARE(service.seeks.back().offset.count(), -30000);

        QVERIFY(sc.dispatchKeyEvent(Qt::Key_Up, Qt::NoModifier, false));
        QVERIFY(service.volumes.back() > 1.0);
        QVERIFY(sc.dispatchKeyEvent(Qt::Key_Down, Qt::NoModifier, false));
        QVERIFY(sc.dispatchKeyEvent(Qt::Key_M, Qt::NoModifier, false));
        QCOMPARE(service.mutes.back(), true);

        QVERIFY(sc.dispatchKeyEvent(Qt::Key_BracketRight, Qt::NoModifier, false));
        QCOMPARE(service.speeds.back(), 1.25);
        QVERIFY(sc.dispatchKeyEvent(Qt::Key_BracketLeft, Qt::NoModifier, false));
        QCOMPARE(service.speeds.back(), 1.0);

        QVERIFY(sc.dispatchKeyEvent(Qt::Key_N, Qt::NoModifier, false));
        QVERIFY(sc.dispatchKeyEvent(Qt::Key_P, Qt::NoModifier, false));
        QCOMPARE(service.nextCount, 1);
        QCOMPARE(service.previousCount, 1);

        QVERIFY(sc.dispatchKeyEvent(Qt::Key_A, Qt::NoModifier, false));
        QVERIFY(service.trackSelections.back().first == TrackKind::Audio);
        QVERIFY(sc.dispatchKeyEvent(Qt::Key_S, Qt::NoModifier, false));
        QVERIFY(service.trackSelections.back().first == TrackKind::Subtitle);

        QVERIFY(sc.dispatchKeyEvent(Qt::Key_Z, Qt::NoModifier, false));
        QCOMPARE(service.subDelayDeltas.back(), -100);
        QVERIFY(sc.dispatchKeyEvent(Qt::Key_X, Qt::NoModifier, false));
        QCOMPARE(service.subDelayDeltas.back(), 100);

        // Fullscreen toggle + Esc exit fullscreen (Esc disabled when not fullscreen).
        QVERIFY(!sc.dispatchKeyEvent(Qt::Key_Escape, Qt::NoModifier, false));
        QVERIFY(sc.dispatchKeyEvent(Qt::Key_F, Qt::NoModifier, false));
        QVERIFY(vm.fullscreen());
        QVERIFY(sc.dispatchKeyEvent(Qt::Key_Escape, Qt::NoModifier, false));
        QVERIFY(!vm.fullscreen());
    }

    void conflictDetectionPersistenceAndReset() {
        ManualDispatcher dispatcher;
        MockPlaybackService service;
        PlaybackViewModel vm(&service, &dispatcher);
        InMemorySettingsStore store;
        ShortcutController sc(&vm, &store);

        // Conflict with existing "Space" binding must be blocked.
        QVERIFY(!sc.remapShortcut(QStringLiteral("audio.mute"), QStringLiteral("Space")));
        QVERIFY(
            sc.lastConflictMessage().contains(QStringLiteral("conflicts"), Qt::CaseInsensitive));
        QCOMPARE(sc.shortcutFor(QStringLiteral("audio.mute")), QStringLiteral("M"));

        // Non-conflicting remap succeeds and updates tooltip + persists.
        QVERIFY(sc.remapShortcut(QStringLiteral("audio.mute"), QStringLiteral("K")));
        QVERIFY(sc.lastConflictMessage().isEmpty());
        QCOMPARE(sc.tooltipWithShortcut(QStringLiteral("audio.mute"), QStringLiteral("Mute")),
                 QStringLiteral("Mute (K)"));

        // Fresh controller loads persisted override.
        ShortcutController reloaded(&vm, &store);
        QCOMPARE(reloaded.shortcutFor(QStringLiteral("audio.mute")), QStringLiteral("K"));
        QVERIFY(!reloaded.dispatchKeyEvent(Qt::Key_M, Qt::NoModifier, false));
        QVERIFY(reloaded.dispatchKeyEvent(Qt::Key_K, Qt::NoModifier, false));
        QCOMPARE(service.mutes.size(), std::size_t{1});

        // Reset restores defaults.
        reloaded.resetToDefaults();
        QCOMPARE(reloaded.shortcutFor(QStringLiteral("audio.mute")), QStringLiteral("M"));
    }

    void textInputSuppressionAndNoSpaceDoubleTriggerInQml() {
        ManualDispatcher dispatcher;
        MockPlaybackService service;
        PlaybackViewModel vm(&service, &dispatcher);
        vm.postStateUpdate(PlaybackState::Playing);
        ShortcutController sc(&vm);

        QQuickView view;
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(1000, 700);
        QQmlComponent component(view.engine(),
                                QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/PlayerScreen.qml")));
        QVERIFY2(!component.isError(), qPrintable(component.errorString()));

        std::unique_ptr<QObject> rootObj(component.create(view.rootContext()));
        auto* rootItem = qobject_cast<QQuickItem*>(rootObj.get());
        QVERIFY(rootItem != nullptr);
        rootItem->setProperty("viewModel", QVariant::fromValue(&vm));
        rootItem->setProperty("shortcutController", QVariant::fromValue(&sc));
        view.setContent(QUrl(), &component, rootItem);
        view.show();
        rootItem->setSize(QSizeF(1000, 700));
        QCoreApplication::processEvents();

        // 1. Text input focused -> Space & M must be suppressed.
        auto* speedBtn = rootItem->findChild<QQuickItem*>(QStringLiteral("speedButton"));
        auto* customInput = rootItem->findChild<QQuickItem*>(QStringLiteral("customSpeedInput"));
        QVERIFY(speedBtn && customInput);
        QMetaObject::invokeMethod(speedBtn, "clicked");
        QCoreApplication::processEvents();
        customInput->forceActiveFocus();
        QCoreApplication::processEvents();
        QVERIFY(customInput->hasActiveFocus());

        QTest::keyClick(&view, Qt::Key_Space);
        QTest::keyClick(&view, Qt::Key_M);
        QCoreApplication::processEvents();
        QCOMPARE(service.pauseCount, 0);
        QCOMPARE(service.mutes.size(), std::size_t{0});

        // Close speed menu and focus playPauseButton -> Space fires exactly once, not twice.
        QTest::keyClick(&view, Qt::Key_Escape);
        QCoreApplication::processEvents();
        auto* playPauseBtn = rootItem->findChild<QQuickItem*>(QStringLiteral("playPauseButton"));
        QVERIFY(playPauseBtn != nullptr);
        playPauseBtn->forceActiveFocus();
        QCoreApplication::processEvents();

        QTest::keyClick(&view, Qt::Key_Space);
        QCoreApplication::processEvents();
        QCOMPARE(service.pauseCount, 1);
    }
};

QTEST_MAIN(ShortcutsTest)
#include "test_shortcuts.moc"
