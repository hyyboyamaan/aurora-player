#include "aurora/app/CliParser.hpp"
#include "aurora/app/SingleInstanceGuard.hpp"
#include "aurora/app/composition/AppComposition.hpp"
#include "aurora/app/concurrency/IDispatcher.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/app/qt/QtSingleInstanceChannel.hpp"
#include "aurora/domain/BuildInfo.hpp"
#include "aurora/platform/QtFileOpener.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"
#include "aurora/ui/bridge/ShortcutController.hpp"
#include "aurora/ui/bridge/Theme.hpp"
#include "aurora/ui/bridge/VideoSurface.hpp"
#include "aurora/ui/bridge/WindowGeometry.hpp"

#ifdef AURORA_HAS_MPV
#include "aurora/playback/mpv/MpvEngine.hpp"
#include "aurora/playback/mpv/MpvPreviewDecoder.hpp"
#endif

#include "aurora/ui/bridge/SeekPreviewBridge.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileOpenEvent>
#include <QGuiApplication>
#include <QMetaObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QScreen>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <chrono>
#include <cstdint>
#include <cstdlib>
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

class FileOpenEventFilter final : public QObject {
  public:
    explicit FileOpenEventFilter(aurora::ui::bridge::PlaybackViewModel& vm,
                                 QObject* parent = nullptr)
        : QObject(parent), vm_(vm) {}

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::FileOpen) {
            const auto* openEv = static_cast<const QFileOpenEvent*>(event);
            const QString target =
                openEv->file().isEmpty() ? openEv->url().toString() : openEv->file();
            if (!target.isEmpty()) {
                vm_.openLocalFile(target);
            }
            return true;
        }
        return QObject::eventFilter(watched, event);
    }

  private:
    aurora::ui::bridge::PlaybackViewModel& vm_;
};

} // namespace

int main(int argc, char* argv[]) {
    // Qt 6 on Windows defaults to Direct3D 11; force OpenGL before any QQuickWindow exists.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    if (QQuickWindow::graphicsApi() != QSGRendererInterface::OpenGL) {
        std::cerr << "FATAL: OpenGL graphics API is unavailable for Qt Quick.\n";
        return 1;
    }

    // Keep Qt 6 default fractional HiDPI scaling (PassThrough) so UI uses logical units
    // while VideoSurface renders at physical pixels.
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationDomain(QStringLiteral(AURORA_APP_ID));
    QGuiApplication::setOrganizationName(QStringLiteral(AURORA_APP_ID));
    QGuiApplication::setApplicationName(QStringLiteral(AURORA_DISPLAY_NAME));
    QGuiApplication::setApplicationVersion(
        QString::fromUtf8(aurora::domain::BuildInfo::version().data(),
                          static_cast<qsizetype>(aurora::domain::BuildInfo::version().size())));

    const bool smokeExit = qEnvironmentVariableIsSet("AURORA_SMOKE_TEST_EXIT");
    std::vector<std::string> rawArgs;
    const QStringList qtArgs = QCoreApplication::arguments();
    rawArgs.reserve(static_cast<std::size_t>(qtArgs.size()));
    for (const QString& a : qtArgs) {
        rawArgs.push_back(a.toUtf8().toStdString());
    }
    const auto cliResult = aurora::app::CliParser::parse(rawArgs);
    if (!cliResult.ok) {
        std::cerr << cliResult.error << '\n';
        return 2;
    }
    if (cliResult.action == aurora::app::CliAction::ShowHelp ||
        cliResult.action == aurora::app::CliAction::ShowVersion) {
        std::cout << cliResult.output;
        return 0;
    }

    bool e2eSmoke = qEnvironmentVariableIsSet("AURORA_E2E_SMOKE") || cliResult.options.e2eSmoke;
    const bool openGallery = cliResult.options.openGallery;
    const auto& cliOptions = cliResult.options;
    (void)openGallery;

    std::function<void(const aurora::app::ForwardedLaunchRequest&)> onForwardedReady;
    std::vector<aurora::app::ForwardedLaunchRequest> pendingForwarded;
    std::unique_ptr<aurora::app::SingleInstanceGuard> singleInstanceGuard;
    if (!smokeExit && !e2eSmoke && !cliOptions.newInstance) {
        singleInstanceGuard = std::make_unique<aurora::app::SingleInstanceGuard>(
            std::string("aurora-player-single-instance"),
            std::make_unique<aurora::app::qt::QtSingleInstanceChannel>());
        bool staleRecovered = false;
        const auto outcome = singleInstanceGuard->acquireOrForward(
            cliOptions,
            [&onForwardedReady, &pendingForwarded](aurora::app::ForwardedLaunchRequest req) {
                if (onForwardedReady) {
                    onForwardedReady(req);
                } else {
                    pendingForwarded.push_back(std::move(req));
                }
            },
            staleRecovered);
        if (outcome == aurora::app::SingleInstanceOutcome::ForwardedToPrimary) {
            return 0;
        }
    }

    auto composition = aurora::app::composition::AppComposition::createDefault();
    QtMainThreadDispatcher uiDispatcher(&app);

#ifdef AURORA_HAS_MPV
    std::unique_ptr<aurora::playback::mpv::MpvEngine> mpvEngine;
    std::unique_ptr<aurora::app::playback::PlaybackService> playbackService;
    std::unique_ptr<PlaybackObserverBridge> observerBridge;
#endif
    std::unique_ptr<aurora::ui::bridge::PlaybackViewModel> viewModel;

#ifdef AURORA_HAS_MPV
    if (!smokeExit) {
        mpvEngine = std::make_unique<aurora::playback::mpv::MpvEngine>(
            aurora::playback::mpv::MpvEngineConfig{
                .vo = "libmpv",
                .ao = e2eSmoke ? "null" : "",
                .allowNetwork = false,
                .dispatchFn =
                    [&app](std::function<void()> fn) {
                        QMetaObject::invokeMethod(
                            &app, [f = std::move(fn)]() mutable { f(); }, Qt::QueuedConnection);
                    },
            });
        if (!mpvEngine->isInitialized() || mpvEngine->videoRenderer() == nullptr) {
            std::cerr << "FATAL: MpvEngine (vo=libmpv) failed to initialize.\n";
            composition->shutdown();
            return 1;
        }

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
    viewModel = std::make_unique<aurora::ui::bridge::PlaybackViewModel>(nullptr, &uiDispatcher);
#endif

    if (auto res = composition->settingsStore().get("playback.skipForwardSeconds");
        res.isOk() && res.value().has_value()) {
        if (const auto* val = std::get_if<std::int64_t>(&*res.value())) {
            viewModel->setSkipForwardSeconds(static_cast<int>(*val));
        }
    }
    if (auto res = composition->settingsStore().get("playback.skipBackwardSeconds");
        res.isOk() && res.value().has_value()) {
        if (const auto* val = std::get_if<std::int64_t>(&*res.value())) {
            viewModel->setSkipBackwardSeconds(static_cast<int>(*val));
        }
    }
    if (auto res = composition->settingsStore().get("playback.exactSeek");
        res.isOk() && res.value().has_value()) {
        if (const auto* val = std::get_if<bool>(&*res.value())) {
            viewModel->setExactSeek(*val);
        }
    }

    aurora::platform::QtFileOpener fileOpener;
    viewModel->setFileOpener(&fileOpener);
    viewModel->setSettingsStore(&composition->settingsStore());
    viewModel->setLogger(&composition->logger());

    FileOpenEventFilter fileOpenFilter(*viewModel, &app);
    app.installEventFilter(&fileOpenFilter);

    aurora::ui::bridge::ShortcutController shortcutController(viewModel.get(),
                                                              &composition->settingsStore());
#ifdef AURORA_HAS_MPV
    aurora::playback::mpv::MpvPreviewDecoder previewDecoder;
    aurora::ui::bridge::SeekPreviewBridge seekPreviewBridge(
        smokeExit || e2eSmoke ? nullptr : &previewDecoder);
#else
    aurora::ui::bridge::SeekPreviewBridge seekPreviewBridge(nullptr);
#endif

    QObject::connect(
        viewModel.get(), &aurora::ui::bridge::PlaybackViewModel::durationMsChanged,
        &seekPreviewBridge, [&seekPreviewBridge, vmPtr = viewModel.get()]() {
            const QString mediaPath = vmPtr->currentMediaPath();
            if (!mediaPath.isEmpty() && vmPtr->durationMs() > 0) {
                const bool isNet =
                    mediaPath.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
                    mediaPath.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive);
                seekPreviewBridge.setMediaSource(mediaPath, vmPtr->durationMs(), isNet);
            } else {
                seekPreviewBridge.clearMediaSource();
            }
        });
    QObject::connect(viewModel.get(), &aurora::ui::bridge::PlaybackViewModel::playbackStateChanged,
                     &seekPreviewBridge, [&seekPreviewBridge, vmPtr = viewModel.get()]() {
                         if (vmPtr->playbackState() == QStringLiteral("Idle")) {
                             seekPreviewBridge.clearMediaSource();
                         }
                     });

    int exitCode = 0;
    {
        QQmlApplicationEngine engine;
        engine.addImageProvider(QStringLiteral("aurora-preview"),
                                seekPreviewBridge.createImageProvider());
        engine.rootContext()->setContextProperty(QStringLiteral("appPlaybackViewModel"),
                                                 viewModel.get());
        engine.rootContext()->setContextProperty(QStringLiteral("appFileOpener"), &fileOpener);

        bool loadFailed = false;
        QObject::connect(&engine, &QQmlEngine::warnings, &app,
                         [](const QList<QQmlError>& warnings) {
                             for (const auto& w : warnings) {
                                 std::cerr << "QML WARNING: " << w.toString().toStdString() << "\n";
                             }
                         });
        QObject::connect(
            &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
            [&loadFailed]() {
                loadFailed = true;
                std::cerr << "FATAL: Failed to load Aurora QML shell (Main.qml).\n";
                QCoreApplication::exit(1);
            },
            Qt::QueuedConnection);

        const QUrl mainQmlUrl(QStringLiteral("qrc:/qt/qml/Aurora/Ui/Main.qml"));
        engine.load(mainQmlUrl);
        if (engine.rootObjects().isEmpty() || loadFailed) {
            std::cerr << "FATAL: QML root objects empty; exiting non-zero.\n";
#ifdef AURORA_HAS_MPV
            if (mpvEngine) {
                mpvEngine->shutdown();
            }
#endif
            composition->shutdown();
            return 1;
        }

        engine.rootObjects().first()->setProperty("playbackViewModel",
                                                  QVariant::fromValue(viewModel.get()));
        engine.rootObjects().first()->setProperty("shortcutController",
                                                  QVariant::fromValue(&shortcutController));
        engine.rootObjects().first()->setProperty("seekPreviewBridge",
                                                  QVariant::fromValue(&seekPreviewBridge));
        if (auto* playerScreen =
                engine.rootObjects().first()->findChild<QObject*>(QStringLiteral("playerScreen"))) {
            QObject::connect(&fileOpener, &aurora::platform::QtFileOpener::dialogRequested,
                             playerScreen,
                             [playerScreen](int mode, const QStringList& nameFilters,
                                            const QUrl& initialFolder) {
                                 QMetaObject::invokeMethod(
                                     playerScreen, "openPlatformDialog", Q_ARG(int, mode),
                                     Q_ARG(QStringList, nameFilters), Q_ARG(QUrl, initialFolder));
                             });
            QObject::connect(playerScreen, SIGNAL(platformSelectionAccepted(QList<QUrl>)),
                             &fileOpener, SLOT(completeSelection(QList<QUrl>)));
            QObject::connect(playerScreen, SIGNAL(platformSelectionCancelled()), &fileOpener,
                             SLOT(cancelSelection()));
        }

        if (auto* theme = engine.singletonInstance<aurora::ui::bridge::Theme*>(
                QStringLiteral("Aurora.Ui"), QStringLiteral("Theme"))) {
            QString themeMode = QStringLiteral("system");
            if (auto res = composition->settingsStore().get("ui.theme");
                res.isOk() && res.value().has_value()) {
                if (const auto* s = std::get_if<std::string>(&*res.value())) {
                    themeMode = QString::fromUtf8(s->data(), static_cast<qsizetype>(s->size()));
                }
            }
            bool reducedMotion = false;
            if (auto res = composition->settingsStore().get("ui.reducedMotion");
                res.isOk() && res.value().has_value()) {
                if (const auto* b = std::get_if<bool>(&*res.value())) {
                    reducedMotion = *b;
                }
            }
            theme->applyUiSettings(themeMode, reducedMotion);
        }

#ifdef AURORA_HAS_DEV_GALLERY
        if (openGallery) {
            QMetaObject::invokeMethod(engine.rootObjects().first(), "openDevGallery");
        }
#endif

        auto* videoSurface =
            engine.rootObjects().first()->findChild<aurora::ui::bridge::VideoSurface*>(
                QStringLiteral("videoSurface"));

        if (auto* mainWindow = qobject_cast<QQuickWindow*>(engine.rootObjects().first())) {
            const auto collectScreenRects = []() {
                QList<QRect> rects;
                for (const QScreen* scr : QGuiApplication::screens()) {
                    if (scr != nullptr) {
                        rects.push_back(scr->availableGeometry());
                    }
                }
                return rects;
            };
            const auto primaryRect = []() {
                const QScreen* primary = QGuiApplication::primaryScreen();
                return primary != nullptr ? primary->availableGeometry() : QRect(0, 0, 1280, 720);
            };

            if (!smokeExit && !e2eSmoke) {
                const auto restored = aurora::ui::bridge::WindowGeometryManager::load(
                    composition->settingsStore(), collectScreenRects(), primaryRect());
                mainWindow->setGeometry(restored.x, restored.y, restored.width, restored.height);
                if (restored.maximized) {
                    mainWindow->setVisibility(QWindow::Maximized);
                }

                auto persistGeometry = [mainWindow, store = &composition->settingsStore()]() {
                    if (mainWindow->visibility() == QWindow::FullScreen ||
                        mainWindow->visibility() == QWindow::Minimized) {
                        return;
                    }
                    aurora::ui::bridge::WindowGeometryState state{
                        .x = mainWindow->x(),
                        .y = mainWindow->y(),
                        .width = mainWindow->width(),
                        .height = mainWindow->height(),
                        .maximized = (mainWindow->visibility() == QWindow::Maximized),
                    };
                    aurora::ui::bridge::WindowGeometryManager::save(*store, state);
                };
                QObject::connect(mainWindow, &QWindow::xChanged, &app,
                                 [persistGeometry](int) { persistGeometry(); });
                QObject::connect(mainWindow, &QWindow::yChanged, &app,
                                 [persistGeometry](int) { persistGeometry(); });
                QObject::connect(mainWindow, &QWindow::widthChanged, &app,
                                 [persistGeometry](int) { persistGeometry(); });
                QObject::connect(mainWindow, &QWindow::heightChanged, &app,
                                 [persistGeometry](int) { persistGeometry(); });
                QObject::connect(mainWindow, &QWindow::visibilityChanged, &app,
                                 [persistGeometry](QWindow::Visibility) { persistGeometry(); });
            }

            QObject::connect(
                &app, &QGuiApplication::screenRemoved, mainWindow,
                [mainWindow, collectScreenRects, primaryRect](QScreen*) {
                    if (mainWindow->visibility() == QWindow::FullScreen) {
                        return;
                    }
                    const aurora::ui::bridge::WindowGeometryState current{
                        .x = mainWindow->x(),
                        .y = mainWindow->y(),
                        .width = mainWindow->width(),
                        .height = mainWindow->height(),
                        .maximized = (mainWindow->visibility() == QWindow::Maximized),
                    };
                    const auto validated = aurora::ui::bridge::WindowGeometryManager::validate(
                        current, collectScreenRects(), primaryRect());
                    if (validated.x != current.x || validated.y != current.y ||
                        validated.width != current.width || validated.height != current.height) {
                        mainWindow->setGeometry(validated.x, validated.y, validated.width,
                                                validated.height);
                    }
                });
        }

        const auto applyStartupCli = [vm = viewModel.get(), cliOptions]() {
            if (cliOptions.fullscreen) {
                vm->setFullscreen(true);
            }
            if (!cliOptions.targets.empty()) {
                QStringList batch;
                for (std::size_t i = 0; i < cliOptions.targets.size(); ++i) {
                    const auto& t = cliOptions.targets[i];
                    const QString qTarget = QString::fromUtf8(
                        t.resolved.data(), static_cast<qsizetype>(t.resolved.size()));
                    if (t.kind == aurora::app::CliTargetKind::LocalDirectory) {
                        vm->openFolder(qTarget);
                    } else if (i == 0 && !cliOptions.enqueue) {
                        vm->openLocalFile(qTarget);
                    } else {
                        batch.push_back(qTarget);
                    }
                }
                if (!batch.isEmpty()) {
                    vm->openLocalFiles(batch);
                }
                if (cliOptions.startSeconds.has_value()) {
                    vm->seekAbsoluteMs(static_cast<qint64>(*cliOptions.startSeconds * 1000.0));
                }
                if (cliOptions.paused) {
                    vm->pause();
                }
            }
        };

        if (!smokeExit && (!cliOptions.targets.empty() || cliOptions.fullscreen)) {
            if (videoSurface != nullptr && videoSurface->videoReady()) {
                applyStartupCli();
            } else if (videoSurface != nullptr) {
                auto conn = std::make_shared<QMetaObject::Connection>();
                *conn = QObject::connect(videoSurface,
                                         &aurora::ui::bridge::VideoSurface::videoReadyChanged, &app,
                                         [videoSurface, applyStartupCli, conn]() {
                                             if (videoSurface->videoReady()) {
                                                 QObject::disconnect(*conn);
                                                 applyStartupCli();
                                             }
                                         });
            }
        }

        auto* mainWinPtr = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
        onForwardedReady = [vm = viewModel.get(),
                            mainWinPtr](const aurora::app::ForwardedLaunchRequest& req) {
            if (mainWinPtr != nullptr) {
                mainWinPtr->show();
                mainWinPtr->raise();
                mainWinPtr->requestActivate();
            }
            if (req.fullscreen) {
                vm->setFullscreen(true);
            }
            if (!req.targets.empty()) {
                QStringList batch;
                for (std::size_t i = 0; i < req.targets.size(); ++i) {
                    const QString qTarget = QString::fromUtf8(
                        req.targets[i].data(), static_cast<qsizetype>(req.targets[i].size()));
                    if (i == 0 && !req.enqueue) {
                        vm->openLocalFile(qTarget);
                    } else {
                        batch.push_back(qTarget);
                    }
                }
                if (!batch.isEmpty()) {
                    vm->openLocalFiles(batch);
                }
                if (req.startSeconds.has_value()) {
                    vm->seekAbsoluteMs(static_cast<qint64>(*req.startSeconds * 1000.0));
                }
                if (req.paused) {
                    vm->pause();
                }
            }
        };
        for (const auto& queued : pendingForwarded) {
            onForwardedReady(queued);
        }
        pendingForwarded.clear();

#ifdef AURORA_HAS_MPV
        QTimer pumpTimer(&app);
        if (mpvEngine) {
            QObject::connect(&pumpTimer, &QTimer::timeout, &app,
                             [raw = mpvEngine.get()]() { raw->pumpEvents(); });
            pumpTimer.start(16);
        }
#endif

        QTimer e2eTimer(&app);
        QElapsedTimer totalTimer;
        QElapsedTimer playTimer;
        qint64 startPosMs = -1;
        if (e2eSmoke && !smokeExit) {
            totalTimer.start();
            QObject::connect(
                &e2eTimer, &QTimer::timeout, &app,
                [&totalTimer, &playTimer, &startPosMs, videoSurface, vm = viewModel.get()]() {
                    if (totalTimer.elapsed() > 25000) {
                        std::cerr << "FAIL: e2e-smoke timed out waiting for playback progress.\n";
                        QCoreApplication::exit(1);
                        return;
                    }
                    if (!vm->errorMessageKey().isEmpty()) {
                        std::cerr << "FAIL: e2e-smoke playback error: "
                                  << vm->errorMessageKey().toStdString() << "\n";
                        QCoreApplication::exit(1);
                        return;
                    }
                    if (videoSurface != nullptr && !videoSurface->renderError().isEmpty()) {
                        std::cerr << "FAIL: e2e-smoke render error: "
                                  << videoSurface->renderError().toStdString() << "\n";
                        QCoreApplication::exit(1);
                        return;
                    }
                    if (vm->playbackState() == QStringLiteral("Playing")) {
                        if (!playTimer.isValid()) {
                            playTimer.start();
                            startPosMs = vm->positionMs();
                        } else if (playTimer.elapsed() >= 2200) {
                            const std::uint64_t frames =
                                videoSurface ? videoSurface->renderedFrameCount() : 0;
                            const qint64 endPosMs = vm->positionMs();
                            if (frames >= 20 && endPosMs > startPosMs) {
                                std::cout << "PASS: e2e-smoke frames=" << frames
                                          << " startMs=" << startPosMs << " endMs=" << endPosMs
                                          << " elapsedMs=" << playTimer.elapsed() << "\n";
                                QCoreApplication::exit(0);
                            } else if (playTimer.elapsed() >= 5000) {
                                std::cerr
                                    << "FAIL: e2e-smoke insufficient progress frames=" << frames
                                    << " startMs=" << startPosMs << " endMs=" << endPosMs << "\n";
                                QCoreApplication::exit(1);
                            }
                        }
                    }
                });
            e2eTimer.start(50);
        }

        // Smoke-test exit hook (used with QT_QPA_PLATFORM=offscreen in CI/CTest)
        if (smokeExit) {
            QTimer::singleShot(0, &app, &QCoreApplication::quit);
        }

        exitCode = QGuiApplication::exec();
    }

    // Destroy QQmlApplicationEngine & VideoSurface, then service/VM, before shutting down
    // MpvEngine.
    viewModel.reset();
#ifdef AURORA_HAS_MPV
    observerBridge.reset();
    playbackService.reset();
    if (mpvEngine) {
        mpvEngine->shutdown();
    }
#endif
    composition->shutdown();
    return exitCode;
}
