#include "aurora/app/composition/AppComposition.hpp"
#include "aurora/app/concurrency/IDispatcher.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/domain/BuildInfo.hpp"
#include "aurora/platform/QtFileOpener.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"
#include "aurora/ui/bridge/ShortcutController.hpp"
#include "aurora/ui/bridge/Theme.hpp"

#ifdef AURORA_HAS_MPV
#include "aurora/playback/mpv/MpvEngine.hpp"
#endif

#include <QCoreApplication>
#include <QGuiApplication>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>

#ifndef AURORA_APP_ID
#define AURORA_APP_ID "org.example.aurora"
#endif

#ifndef AURORA_DISPLAY_NAME
#define AURORA_DISPLAY_NAME "Aurora Player (Provisional)"
#endif

namespace {

class QtMainThreadDispatcher final : public aurora::app::concurrency::IDispatcher {
  public:
    explicit QtMainThreadDispatcher(QObject* target)
        : target_(target), targetThread_(QThread::currentThread()) {}

    void post(aurora::app::concurrency::Task task) override {
        if (!task || !target_) {
            return;
        }
        QMetaObject::invokeMethod(
            target_, [fn = std::move(task)]() mutable { fn(); }, Qt::QueuedConnection);
    }

    void postDelayed(std::chrono::milliseconds delay,
                     aurora::app::concurrency::Task task) override {
        if (!task || !target_) {
            return;
        }
        QTimer::singleShot(static_cast<int>(delay.count()), target_,
                           [fn = std::move(task)]() mutable { fn(); });
    }

    [[nodiscard]] bool isCurrentThread() const noexcept override {
        return QThread::currentThread() == targetThread_;
    }

  private:
    QObject* target_;
    QThread* targetThread_;
};

class PlaybackObserverBridge final : public aurora::app::playback::IPlaybackServiceObserver {
  public:
    explicit PlaybackObserverBridge(aurora::ui::bridge::PlaybackViewModel& vm) : vm_(vm) {}

    void onPlaybackStateChanged(aurora::domain::playback::PlaybackState state) override {
        vm_.postStateUpdate(state);
    }
    void onPlaybackPositionChanged(const aurora::domain::playback::PlaybackPosition& pos) override {
        vm_.postPositionUpdate(pos);
    }
    void onPlaybackError(const aurora::domain::errors::Error& err) override {
        vm_.postErrorUpdate(err);
    }
    void onPlaybackVolumeChanged(double volume01) override {
        vm_.postVolumeUpdate(volume01);
    }
    void onPlaybackMuteChanged(bool muted) override {
        vm_.postMuteUpdate(muted);
    }
    void onPlaybackSpeedChanged(double speed) override {
        vm_.postSpeedUpdate(speed);
    }
    void onPlaybackTracksChanged(
        const std::vector<aurora::domain::playback::TrackInfo>& tracks) override {
        vm_.postTracksUpdate(tracks);
    }
    void onPlaybackAudioDelayChanged(std::int64_t delayMs) override {
        vm_.postAudioDelayUpdate(delayMs);
    }
    void onPlaybackSubDelayChanged(std::int64_t delayMs) override {
        vm_.postSubDelayUpdate(delayMs);
    }

  private:
    aurora::ui::bridge::PlaybackViewModel& vm_;
};

} // namespace

int main(int argc, char* argv[]) {
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationDomain(QStringLiteral(AURORA_APP_ID));
    QGuiApplication::setOrganizationName(QStringLiteral(AURORA_APP_ID));
    QGuiApplication::setApplicationName(QStringLiteral(AURORA_DISPLAY_NAME));
    QGuiApplication::setApplicationVersion(
        QString::fromUtf8(aurora::domain::BuildInfo::version().data(),
                          static_cast<qsizetype>(aurora::domain::BuildInfo::version().size())));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    auto composition = aurora::app::composition::AppComposition::createDefault();
    QtMainThreadDispatcher uiDispatcher(&app);

#ifdef AURORA_HAS_MPV
    auto mpvEngine =
        std::make_unique<aurora::playback::mpv::MpvEngine>(aurora::playback::mpv::MpvEngineConfig{
            .vo = "libmpv",
            .ao = "audiotrack,opensles,null",
            .allowNetwork = false,
            .dispatchFn =
                [&app](std::function<void()> fn) {
                    QMetaObject::invokeMethod(
                        &app, [f = std::move(fn)]() mutable { f(); }, Qt::QueuedConnection);
                },
        });
    std::unique_ptr<aurora::app::playback::PlaybackService> playbackService;
    std::unique_ptr<PlaybackObserverBridge> observerBridge;
    std::unique_ptr<aurora::ui::bridge::PlaybackViewModel> viewModel;
    if (mpvEngine->isInitialized() && mpvEngine->videoRenderer() != nullptr) {
        playbackService = std::make_unique<aurora::app::playback::PlaybackService>(
            *mpvEngine, uiDispatcher, composition->fileSystem(), composition->logger(),
            &composition->settingsStore(), &composition->clock());
        viewModel = std::make_unique<aurora::ui::bridge::PlaybackViewModel>(playbackService.get(),
                                                                            &uiDispatcher);
        viewModel->setVideoRenderer(mpvEngine->videoRenderer());
        observerBridge = std::make_unique<PlaybackObserverBridge>(*viewModel);
        playbackService->addObserver(observerBridge.get());
    } else {
        viewModel = std::make_unique<aurora::ui::bridge::PlaybackViewModel>(nullptr, &uiDispatcher);
    }
#else
    auto viewModel =
        std::make_unique<aurora::ui::bridge::PlaybackViewModel>(nullptr, &uiDispatcher);
#endif

    aurora::platform::QtFileOpener fileOpener;
    viewModel->setFileOpener(&fileOpener);
    viewModel->setSettingsStore(&composition->settingsStore());
    viewModel->setLogger(&composition->logger());

    aurora::ui::bridge::ShortcutController shortcutController(viewModel.get(),
                                                              &composition->settingsStore());

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("appPlaybackViewModel"),
                                             viewModel.get());
    engine.rootContext()->setContextProperty(QStringLiteral("appFileOpener"), &fileOpener);

    bool loadFailed = false;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [&loadFailed]() {
            loadFailed = true;
            std::cerr << "FATAL: Failed to load Aurora Android QML shell (Main.qml).\n";
            QCoreApplication::exit(1);
        },
        Qt::QueuedConnection);

    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/Main.qml")));
    if (engine.rootObjects().isEmpty() || loadFailed) {
        composition->shutdown();
        return 1;
    }

    engine.rootObjects().first()->setProperty("playbackViewModel",
                                              QVariant::fromValue(viewModel.get()));
    engine.rootObjects().first()->setProperty("shortcutController",
                                              QVariant::fromValue(&shortcutController));

    const int rc = app.exec();
#ifdef AURORA_HAS_MPV
    if (observerBridge && playbackService) {
        playbackService->removeObserver(observerBridge.get());
    }
    if (mpvEngine) {
        mpvEngine->shutdown();
    }
#endif
    composition->shutdown();
    return rc;
}
