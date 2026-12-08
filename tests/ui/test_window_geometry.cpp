#include "aurora/app/IPlaybackService.hpp"
#include "aurora/app/ISettingsStore.hpp"
#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"
#include "aurora/ui/bridge/VideoSurface.hpp"
#include "aurora/ui/bridge/WindowGeometry.hpp"

#include <QGuiApplication>
#include <QQuickView>
#include <QtTest/QtTest>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace aurora::app;
using namespace aurora::app::concurrency;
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

class DisplayMockPlaybackService final : public IPlaybackService {
  public:
    std::vector<double> refreshRatesHz{};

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
    Result<void> setDisplayRefreshRateHz(double hz) override {
        refreshRatesHz.push_back(hz);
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

class WindowGeometryTests final : public QObject {
    Q_OBJECT

  private slots:
    void defaultQtHiDpiPolicyIsFractionalPassThrough() {
        QCOMPARE(QGuiApplication::highDpiScaleFactorRoundingPolicy(),
                 Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    }

    void validatesOnScreenAndOffScreenGeometry() {
        const QRect primary(0, 0, 1920, 1040);
        const QRect secondary(1920, 0, 2560, 1400);
        const QList<QRect> dualScreens{primary, secondary};

        // Valid window on secondary monitor stays on secondary monitor.
        const WindowGeometryState onSecondary{
            .x = 2100, .y = 120, .width = 1280, .height = 720, .maximized = false};
        const auto kept = WindowGeometryManager::validate(onSecondary, dualScreens, primary);
        QCOMPARE(kept.x, 2100);
        QCOMPARE(kept.y, 120);
        QCOMPARE(kept.width, 1280);
        QCOMPARE(kept.height, 720);
        QVERIFY(!kept.maximized);

        // After secondary monitor is unplugged, window is centered on primary.
        const QList<QRect> singleScreen{primary};
        const auto relocated = WindowGeometryManager::validate(onSecondary, singleScreen, primary);
        QVERIFY(
            primary.contains(QRect(relocated.x, relocated.y, relocated.width, relocated.height)));
        QCOMPARE(relocated.width, 1280);
        QCOMPARE(relocated.height, 720);

        // Undersized / oversized / off-screen top bar are clamped safely.
        const WindowGeometryState bad{
            .x = -500, .y = -200, .width = 120, .height = 90, .maximized = true};
        const auto clamped = WindowGeometryManager::validate(bad, singleScreen, primary);
        QCOMPARE(clamped.width, WindowGeometryManager::kDefaultMinWidth);
        QCOMPARE(clamped.height, WindowGeometryManager::kDefaultMinHeight);
        QVERIFY(clamped.x >= primary.x());
        QVERIFY(clamped.y >= primary.y());
        QVERIFY(clamped.maximized);
    }

    void persistsAndRestoresGeometryRoundTrip() {
        InMemorySettingsStore store;
        const QRect primary(0, 0, 1920, 1040);
        const QList<QRect> screens{primary};

        const WindowGeometryState saved{
            .x = 180, .y = 90, .width = 1100, .height = 700, .maximized = true};
        WindowGeometryManager::save(store, saved);

        const auto loaded = WindowGeometryManager::load(store, screens, primary);
        QCOMPARE(loaded.x, 180);
        QCOMPARE(loaded.y, 90);
        QCOMPARE(loaded.width, 1100);
        QCOMPARE(loaded.height, 700);
        QVERIFY(loaded.maximized);

        // Saving off-screen geometry and loading with only primary connected relocates it.
        WindowGeometryManager::save(
            store, WindowGeometryState{.x = 4000, .y = 100, .width = 1024, .height = 640});
        const auto relocated = WindowGeometryManager::load(store, screens, primary);
        QVERIFY(
            primary.contains(QRect(relocated.x, relocated.y, relocated.width, relocated.height)));
    }

    void videoSurfaceTracksPhysicalPixelsAndDisplayRefreshRate() {
        if (qEnvironmentVariable("QT_QPA_PLATFORM", "native") == "offscreen") {
            QSKIP("needs-hw; GL context unavailable under offscreen platform", SkipAll);
        }
        ManualDispatcher dispatcher;
        DisplayMockPlaybackService service;
        PlaybackViewModel vm(&service, &dispatcher);

        QQuickView view;
        view.resize(800, 450);
        VideoSurface surface;
        surface.setViewModel(&vm);
        surface.setSize(QSizeF(800, 450));
        surface.setParentItem(view.contentItem());
        view.show();
        QCoreApplication::processEvents();

        const qreal dpr = view.effectiveDevicePixelRatio();
        QCOMPARE(surface.devicePixelRatio(), dpr);
        QCOMPARE(surface.physicalPixelSize(), QSize(qRound(800.0 * dpr), qRound(450.0 * dpr)));

        vm.setDisplayRefreshRateHz(120.0);
        QCOMPARE(vm.displayRefreshRateHz(), 120.0);
        QVERIFY(!service.refreshRatesHz.empty());
        QCOMPARE(service.refreshRatesHz.back(), 120.0);
    }
};

QTEST_MAIN(WindowGeometryTests)
#include "test_window_geometry.moc"
