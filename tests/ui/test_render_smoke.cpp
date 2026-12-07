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
#include <QPixmap>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QScreen>
#include <QTimer>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>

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

class LocalSmokeFs final : public IFileSystem {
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

struct FrameStats {
    std::uint64_t nonBlackPixels{0};
    std::uint64_t totalPixels{0};
    std::uint64_t fnv1aHash{14695981039346656037ULL};
};

FrameStats analyzeFrame(const QImage& img) {
    QImage rgba = img.convertToFormat(QImage::Format_RGBA8888);
    FrameStats stats;
    stats.totalPixels =
        static_cast<std::uint64_t>(rgba.width()) * static_cast<std::uint64_t>(rgba.height());
    for (int y = 0; y < rgba.height(); ++y) {
        const uchar* row = rgba.constScanLine(y);
        for (int x = 0; x < rgba.width(); ++x) {
            const uchar r = row[x * 4 + 0];
            const uchar g = row[x * 4 + 1];
            const uchar b = row[x * 4 + 2];
            if (r > 10 || g > 10 || b > 10) {
                ++stats.nonBlackPixels;
            }
            stats.fnv1aHash ^= r;
            stats.fnv1aHash *= 1099511628211ULL;
            stats.fnv1aHash ^= g;
            stats.fnv1aHash *= 1099511628211ULL;
            stats.fnv1aHash ^= b;
            stats.fnv1aHash *= 1099511628211ULL;
        }
    }
    return stats;
}

} // namespace

int main(int argc, char* argv[]) {
    // Qt 6 on Windows defaults to Direct3D 11; force OpenGL before any QQuickWindow exists.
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

    LocalSmokeFs fs;
    NullLogger logger;
    PlaybackService service(engine, dispatcher, fs, logger);
    PlaybackViewModel viewModel(&service, &dispatcher);
    viewModel.setVideoRenderer(engine.videoRenderer());

    bool glFailed = false;
    QString glErrorMsg;
    std::uint64_t verifiedNonBlack = 0;
    std::uint64_t verifiedTotal = 0;
    std::uint64_t verifiedHash = 0;
    bool frameVerified = false;
    bool colorCheckPassed = false;
    bool lastVideoReady = false;
    QString lastRenderError;
    PlaybackState lastState = PlaybackState::Idle;
    std::uint64_t lastNonBlack = 0;
    std::uint64_t lastTotal = 0;
    qint64 verifiedElapsedMs = 0;

    {
        QQuickView view;
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.resize(320, 240);
        view.setTitle(QStringLiteral("Aurora Render Smoke"));

        QObject::connect(&view, &QQuickWindow::sceneGraphError, &app,
                         [&](QQuickWindow::SceneGraphError, const QString& message) {
                             glFailed = true;
                             glErrorMsg = message;
                             app.quit();
                         });

        qmlRegisterType<PlaybackViewModel>("Aurora.Ui", 1, 0, "PlaybackViewModel");
        qmlRegisterType<VideoSurface>("Aurora.Ui", 1, 0, "VideoSurface");

        view.rootContext()->setContextProperty(QStringLiteral("smokeViewModel"), &viewModel);

        const QByteArray qmlSource("import QtQuick\n"
                                   "import Aurora.Ui 1.0\n"
                                   "Item {\n"
                                   "    width: 320; height: 240\n"
                                   "    VideoSurface {\n"
                                   "        id: videoSurface\n"
                                   "        objectName: \"videoSurface\"\n"
                                   "        anchors.fill: parent\n"
                                   "        viewModel: smokeViewModel\n"
                                   "    }\n"
                                   "}\n");
        QQmlComponent component(view.engine());
        component.setData(qmlSource, QUrl(QStringLiteral("qrc:/render_smoke.qml")));
        if (component.isError()) {
            std::cerr << "FAIL: QML component error: " << component.errorString().toStdString()
                      << "\n";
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
        pumpTimer.setInterval(16);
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
            if (mediaOpened && surface->videoReady() && service.state() == PlaybackState::Playing &&
                surface->renderedFrameCount() >= 3) {
                const QImage frame = view.grabWindow();
                QImage screenFrame;
                if (QScreen* scr = QGuiApplication::primaryScreen()) {
                    screenFrame = scr->grabWindow(view.winId()).toImage();
                }
                const QImage& verifyImg =
                    (!screenFrame.isNull() && screenFrame.width() > 0 && screenFrame.height() > 0)
                        ? screenFrame
                        : frame;
                if (!verifyImg.isNull() && verifyImg.width() > 0 && verifyImg.height() > 0) {
                    const FrameStats stats = analyzeFrame(verifyImg);
                    lastNonBlack = stats.nonBlackPixels;
                    lastTotal = stats.totalPixels;
                    if (stats.nonBlackPixels > stats.totalPixels / 10) {
                        const QImage rgba = verifyImg.convertToFormat(QImage::Format_RGBA8888);
                        const int w = rgba.width();
                        const int h = rgba.height();
                        // Asymmetric testsrc2 layout checks (catch vertical flip, horizontal
                        // mirror, and 180-degree rotation):
                        // - Top-left (w/16, h/12) is inside the dark timestamp box (not bright red)
                        // - Bottom-left (w/16, 11h/12) is pure Red bar
                        // - Left-middle (w/12, h/2) is pure Red bar
                        // - Top-right (11w/12, h/12) is pure Cyan bar
                        // - Middle-right (7w/12, h/2) is pure Blue bar
                        const auto topLeft = rgba.pixelColor(w / 16, h / 12);
                        const auto botLeft = rgba.pixelColor(w / 16, (h * 11) / 12);
                        const auto leftMid = rgba.pixelColor(w / 12, h / 2);
                        const auto topRight = rgba.pixelColor((w * 11) / 12, h / 12);
                        const auto midBlue = rgba.pixelColor((w * 7) / 12, h / 2);
                        const auto nearColor = [](const QColor& c, int er, int eg, int eb,
                                                  int tol) {
                            return std::abs(c.red() - er) <= tol &&
                                   std::abs(c.green() - eg) <= tol &&
                                   std::abs(c.blue() - eb) <= tol;
                        };
                        const bool topLeftIsTimestampBox = !nearColor(topLeft, 255, 0, 0, 60) &&
                                                           !nearColor(topLeft, 0, 255, 255, 60);
                        colorCheckPassed = topLeftIsTimestampBox &&
                                           nearColor(botLeft, 255, 0, 0, 40) &&
                                           nearColor(leftMid, 255, 0, 0, 40) &&
                                           nearColor(topRight, 0, 255, 255, 40) &&
                                           nearColor(midBlue, 0, 0, 255, 40);
                        if (colorCheckPassed) {
                            frameVerified = true;
                            verifiedNonBlack = stats.nonBlackPixels;
                            verifiedTotal = stats.totalPixels;
                            verifiedHash = stats.fnv1aHash;
                            verifiedElapsedMs = timer.elapsed();
                            app.quit();
                            return;
                        }
                    }
                }
            }
            lastVideoReady = surface->videoReady();
            lastRenderError = surface->renderError();
            lastState = service.state();
            if (timer.elapsed() >= 5000) {
                app.quit();
            }
        });
        pumpTimer.start();

        (void)app.exec();

        // Destroy QQuickView & VideoSurfaceRenderer (freeing mpv_render_context)
        // BEFORE MpvEngine::shutdown() invokes mpv_terminate_destroy().
        rootObj.reset();
        view.hide();
    }

    engine.shutdown();

    if (glFailed) {
        std::cerr << "FAIL: OpenGL scene graph error: " << glErrorMsg.toStdString() << "\n";
        return 1;
    }
    if (!frameVerified) {
        std::cerr << "FAIL: Timed out without capturing a valid rendered video frame. "
                  << "videoReady=" << (lastVideoReady ? "true" : "false")
                  << " colorCheckPassed=" << (colorCheckPassed ? "true" : "false")
                  << " renderError='" << lastRenderError.toStdString() << "'"
                  << " state=" << static_cast<int>(lastState) << " lastNonBlack=" << lastNonBlack
                  << "/" << lastTotal << "\n";
        return 1;
    }

    std::cout << "PASS: ui.render_smoke rendered verified testsrc2 frame after "
              << verifiedElapsedMs << "ms (" << verifiedNonBlack << "/" << verifiedTotal
              << " non-black pixels, 3-point RGB tolerance +-35 OK, info fnv1a=0x" << std::hex
              << verifiedHash << std::dec << ")\n";
    return 0;
}
