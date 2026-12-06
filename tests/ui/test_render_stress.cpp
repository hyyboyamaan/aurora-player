#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/app/storage/IFileSystem.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "aurora/playback/mpv/MpvEngine.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"
#include "aurora/ui/bridge/VideoSurface.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTimer>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>

using namespace aurora::app;
using namespace aurora::app::concurrency;
using namespace aurora::app::playback;
using namespace aurora::app::storage;
using namespace aurora::domain::errors;
using namespace aurora::domain::logging;
using namespace aurora::domain::media;
using namespace aurora::domain::playback;
using namespace aurora::playback::mpv;
using namespace aurora::ui::bridge;

namespace {

class LocalStressFs final : public IFileSystem {
  public:
    bool exists(std::string_view path) const noexcept override {
        std::error_code ec;
        return std::filesystem::exists(std::filesystem::path(path), ec);
    }
    Result<void> ensureDirectory(std::string_view) override {
        return Result<void>::ok();
    }
    Result<std::string> readFile(std::string_view path) const override {
        std::ifstream ifs(std::filesystem::path(path), std::ios::binary);
        if (!ifs.is_open()) {
            return Result<std::string>::err(
                makeError(ErrorCode::FileNotFound, "error.file.not_found"));
        }
        return Result<std::string>::ok(
            std::string((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>()));
    }
    Result<void> writeTempAndSync(std::string_view, std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> renameFile(std::string_view, std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> copyFile(std::string_view, std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> removeFile(std::string_view) override {
        return Result<void>::ok();
    }
    Result<void> removeDirectoryRecursive(std::string_view) override {
        return Result<void>::ok();
    }
};

std::uint64_t countNonBlackPixels(const QImage& img) {
    const QImage rgba = img.convertToFormat(QImage::Format_RGBA8888);
    std::uint64_t nonBlack = 0;
    for (int y = 0; y < rgba.height(); ++y) {
        const uchar* row = rgba.constScanLine(y);
        for (int x = 0; x < rgba.width(); ++x) {
            if (row[x * 4 + 0] > 10 || row[x * 4 + 1] > 10 || row[x * 4 + 2] > 10) {
                ++nonBlack;
            }
        }
    }
    return nonBlack;
}

} // namespace

int main(int argc, char* argv[]) {
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    if (QQuickWindow::graphicsApi() != QSGRendererInterface::OpenGL) {
        std::cerr << "FAIL: OpenGL graphics API is unavailable.\n";
        return 1;
    }

    QGuiApplication app(argc, argv);

    const std::filesystem::path fixturePath =
        std::filesystem::path(AURORA_FIXTURES_DIR) / "chapters.mkv";
    if (!std::filesystem::exists(fixturePath)) {
        std::cerr << "FAIL: Fixture not found: " << fixturePath.string() << "\n";
        return 1;
    }

    ManualDispatcher dispatcher;
    MpvEngine engine(MpvEngineConfig{
        .vo = "libmpv",
        .ao = "null",
        .allowNetwork = false,
        .dispatchFn = [&dispatcher](std::function<void()> fn) { dispatcher.post(std::move(fn)); },
    });
    if (!engine.isInitialized() || engine.videoRenderer() == nullptr) {
        std::cerr << "FAIL: MpvEngine (vo=libmpv) failed to initialize.\n";
        return 1;
    }

    LocalStressFs fs;
    NullLogger logger;
    PlaybackService service(engine, dispatcher, fs, logger);
    PlaybackViewModel viewModel(&service, &dispatcher);
    viewModel.setVideoRenderer(engine.videoRenderer());

    bool glFailed = false;
    QString glErrorMsg;
    bool stressCompleted = false;
    bool frameVerified = false;
    std::int64_t contextsCreatedDuringStress = -1;
    int completedToggles = 0;
    std::uint64_t lastBatchFrame = 0;
    std::uint64_t framesRendered = 0;
    std::int64_t startPosMs = -1;
    std::int64_t maxPosMs = 0;
    std::int64_t endPosMs = 0;

    {
        QQuickView view;
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(320, 240);
        view.setTitle(QStringLiteral("Aurora Render Stress"));

        QObject::connect(&view, &QQuickWindow::sceneGraphError, &app,
                         [&](QQuickWindow::SceneGraphError, const QString& message) {
                             glFailed = true;
                             glErrorMsg = message;
                             app.quit();
                         });

        qmlRegisterType<PlaybackViewModel>("Aurora.Ui", 1, 0, "PlaybackViewModel");
        qmlRegisterType<VideoSurface>("Aurora.Ui", 1, 0, "VideoSurface");
        view.rootContext()->setContextProperty(QStringLiteral("stressViewModel"), &viewModel);

        const QByteArray qmlSource("import QtQuick\n"
                                   "import Aurora.Ui 1.0\n"
                                   "Item {\n"
                                   "    width: 320; height: 240\n"
                                   "    VideoSurface {\n"
                                   "        id: videoSurface\n"
                                   "        objectName: \"videoSurface\"\n"
                                   "        anchors.fill: parent\n"
                                   "        viewModel: stressViewModel\n"
                                   "    }\n"
                                   "}\n");
        QQmlComponent component(view.engine());
        component.setData(qmlSource, QUrl(QStringLiteral("qrc:/render_stress.qml")));
        if (component.isError()) {
            std::cerr << "FAIL: QML error: " << component.errorString().toStdString() << "\n";
            engine.shutdown();
            return 1;
        }
        std::unique_ptr<QObject> rootObj(component.create(view.rootContext()));
        auto* rootItem = qobject_cast<QQuickItem*>(rootObj.get());
        if (rootItem == nullptr) {
            std::cerr << "FAIL: Root QQuickItem creation failed.\n";
            engine.shutdown();
            return 1;
        }
        view.setContent(QUrl(), &component, rootItem);
        auto* surface = rootItem->findChild<VideoSurface*>(QStringLiteral("videoSurface"));
        if (surface == nullptr) {
            std::cerr << "FAIL: VideoSurface child not found.\n";
            engine.shutdown();
            return 1;
        }

        view.show();

        bool mediaOpened = false;
        QElapsedTimer timer;
        timer.start();

        QTimer pumpTimer;
        pumpTimer.setInterval(8);
        QObject::connect(&pumpTimer, &QTimer::timeout, &app, [&]() {
            engine.pumpEvents();
            dispatcher.pumpAll();

            if (glFailed) {
                app.quit();
                return;
            }
            if (surface->videoReady() && !mediaOpened) {
                mediaOpened = true;
                service.open(
                    PlaybackOpenRequest{MediaLocator::fromLocalPath(fixturePath.string()).value()},
                    [](Result<void>) {});
            }
            if (mediaOpened && surface->videoReady() && service.state() == PlaybackState::Playing) {
                const auto curPos = service.position().position.count();
                if (startPosMs < 0) {
                    startPosMs = curPos;
                }
                if (curPos > maxPosMs) {
                    maxPosMs = curPos;
                }
                endPosMs = curPos;
            }
            if (mediaOpened && surface->videoReady() && service.state() == PlaybackState::Ended) {
                service.seek(PlaybackSeekTarget{.relative = false,
                                                .exact = false,
                                                .offset = std::chrono::milliseconds{0}},
                             [](Result<void>) {});
            }
            if (mediaOpened && surface->videoReady() && !stressCompleted) {
                constexpr int kTargetToggles = 500;
                const std::uint64_t curFrames = surface->renderedFrameCount();
                // Event-driven pacing: run each 20-toggle batch only after >=1 new frame rendered.
                if (completedToggles < kTargetToggles && curFrames > lastBatchFrame) {
                    lastBatchFrame = curFrames;
                    for (int i = 0; i < 20 && completedToggles < kTargetToggles;
                         ++i, ++completedToggles) {
                        const int mod = completedToggles % 4;
                        if (mod == 0) {
                            view.resize(640, 480);
                        } else if (mod == 1) {
                            view.setWindowStates(Qt::WindowFullScreen);
                        } else if (mod == 2) {
                            view.setWindowStates(Qt::WindowNoState);
                            view.resize(320, 240);
                        } else {
                            view.resize(480, 360);
                        }
                        if ((i % 5) == 4) {
                            QCoreApplication::processEvents();
                        }
                    }
                }
                if (completedToggles >= kTargetToggles) {
                    view.setWindowStates(Qt::WindowNoState);
                    view.resize(320, 240);
                    QCoreApplication::processEvents();
                    contextsCreatedDuringStress =
                        engine.videoRenderer()->resourceCounters().contextsCreated.load();
                    framesRendered = surface->renderedFrameCount();
                    if (service.state() == PlaybackState::Playing) {
                        const QImage frame = view.grabWindow();
                        if (!frame.isNull() && frame.width() > 0 && frame.height() > 0) {
                            const auto total = static_cast<std::uint64_t>(frame.width()) *
                                               static_cast<std::uint64_t>(frame.height());
                            frameVerified = countNonBlackPixels(frame) > total / 10;
                        }
                    }
                    if (frameVerified) {
                        stressCompleted = true;
                        app.quit();
                        return;
                    }
                }
            }
            if (timer.elapsed() >= 35000) {
                app.quit();
            }
        });
        pumpTimer.start();

        (void)app.exec();

        rootObj.reset();
        view.hide();
    }

    const auto& counters = engine.videoRenderer()->resourceCounters();
    const bool countersClean = counters.assertAllZero("render_stress");
    engine.shutdown();

    if (glFailed) {
        std::cerr << "FAIL: OpenGL scene graph error: " << glErrorMsg.toStdString() << "\n";
        return 1;
    }
    if (!stressCompleted || completedToggles < 500) {
        std::cerr << "FAIL: Stress test did not complete 500 toggles (completed="
                  << completedToggles << ")\n";
        return 1;
    }
    if (contextsCreatedDuringStress != 1) {
        std::cerr << "FAIL: Expected contextsCreated==1 across 500 toggles, got "
                  << contextsCreatedDuringStress << "\n";
        return 1;
    }
    if (!frameVerified) {
        std::cerr << "FAIL: Frame verification failed after 500 toggles.\n";
        return 1;
    }
    if (framesRendered < 20) {
        std::cerr << "FAIL: Too few frames rendered during 500 toggles (framesRendered="
                  << framesRendered << ").\n";
        return 1;
    }
    if (startPosMs < 0 || maxPosMs <= startPosMs) {
        std::cerr << "FAIL: Playback position did not advance (startPosMs=" << startPosMs
                  << ", maxPosMs=" << maxPosMs << ", endPosMs=" << endPosMs << ").\n";
        return 1;
    }
    if (!countersClean) {
        std::cerr << "FAIL: Non-zero render resource counters at shutdown.\n";
        return 1;
    }

    std::cout << "PASS: ui.render_stress completed " << completedToggles
              << " resize/fullscreen toggles (framesRendered=" << framesRendered
              << ", startPosMs=" << startPosMs << ", maxPosMs=" << maxPosMs
              << ", endPosMs=" << endPosMs << ", contextsCreated=" << contextsCreatedDuringStress
              << ", activeContexts=" << counters.activeContexts()
              << ", activeFbos=" << counters.activeFramebuffers() << ")\n";
    return 0;
}
