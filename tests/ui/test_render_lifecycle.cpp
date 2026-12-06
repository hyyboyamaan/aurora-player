#include "aurora/app/concurrency/ManualDispatcher.hpp"
#include "aurora/app/playback/PlaybackService.hpp"
#include "aurora/app/storage/IFileSystem.hpp"
#include "aurora/domain/logging/LogSinks.hpp"
#include "aurora/playback/IVideoRenderer.hpp"
#include "aurora/playback/mpv/MpvEngine.hpp"
#include "aurora/ui/bridge/PlaybackViewModel.hpp"
#include "aurora/ui/bridge/VideoSurface.hpp"

#include <QGuiApplication>
#include <QtTest/QtTest>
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
using namespace aurora::playback;
using namespace aurora::playback::mpv;
using namespace aurora::ui::bridge;

namespace {

class FakeNullFs final : public IFileSystem {
  public:
    bool exists(std::string_view) const noexcept override {
        return false;
    }
    Result<void> ensureDirectory(std::string_view) override {
        return Result<void>::ok();
    }
    Result<std::string> readFile(std::string_view) const override {
        return Result<std::string>::err(makeError(ErrorCode::FileNotFound, "error.file.not_found"));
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

class FakeVideoRenderer final : public IVideoRenderer {
  public:
    bool failNextInit{false};

    Result<void> initializeOpenGL(const OpenGLInitParams& params) override {
        if (params.getProcAddress == nullptr) {
            return Result<void>::err(
                makeError(ErrorCode::ConfigurationInvalid, "error.render.missing_proc"));
        }
        if (failNextInit) {
            failNextInit = false;
            return Result<void>::err(makeError(ErrorCode::PlaybackInitFailed,
                                               "error.render.gpu_reset", "simulated GPU reset"));
        }
        if (!initialized_) {
            initialized_ = true;
            counters_.contextsCreated.fetch_add(1, std::memory_order_acq_rel);
            counters_.framebuffersCreated.fetch_add(1, std::memory_order_acq_rel);
            counters_.texturesCreated.fetch_add(1, std::memory_order_acq_rel);
        }
        return Result<void>::ok();
    }

    void setUpdateCallback(std::function<void()> cb) override {
        updateCb_ = std::move(cb);
    }
    bool update() override {
        return initialized_;
    }

    Result<void> renderOpenGL(const RenderTargetFbo& target) override {
        if (!initialized_) {
            return Result<void>::err(
                makeError(ErrorCode::InternalInvalidState, "error.render.not_init"));
        }
        if (target.width <= 0 || target.height <= 0) {
            return Result<void>::ok();
        }
        return Result<void>::ok();
    }

    void reportSwap() noexcept override {}

    void releaseOpenGL() noexcept override {
        if (initialized_) {
            initialized_ = false;
            counters_.texturesDestroyed.fetch_add(1, std::memory_order_acq_rel);
            counters_.framebuffersDestroyed.fetch_add(1, std::memory_order_acq_rel);
            counters_.contextsDestroyed.fetch_add(1, std::memory_order_acq_rel);
        }
    }

    bool isInitialized() const noexcept override {
        return initialized_;
    }
    RenderResourceCounters& resourceCounters() noexcept override {
        return counters_;
    }
    const RenderResourceCounters& resourceCounters() const noexcept override {
        return counters_;
    }

  private:
    bool initialized_{false};
    std::function<void()> updateCb_{};
    RenderResourceCounters counters_{};
};

void* dummyProcAddress(void*, const char*) {
    return reinterpret_cast<void*>(0x1);
}

} // namespace

class RenderLifecycleTests final : public QObject {
    Q_OBJECT

  private slots:
    void resizeStormCreatesContextOnceAndCleansUp() {
        FakeVideoRenderer renderer;
        PlaybackViewModel vm;
        vm.setVideoRenderer(&renderer);

        VideoSurface surface;
        surface.setViewModel(&vm);

        const OpenGLInitParams params{&dummyProcAddress, nullptr};
        QVERIFY(surface.synchronizeRendererForTest(&renderer, params, 1280, 720));
        QCOMPARE(renderer.resourceCounters().contextsCreated.load(), 1);
        QCOMPARE(renderer.resourceCounters().activeContexts(), 1);

        // 100 rapid resizes + zero-size minimize + restore must NOT recreate context
        for (int i = 0; i < 100; ++i) {
            if (i % 10 == 5) {
                QVERIFY(!surface.synchronizeRendererForTest(&renderer, params, 0, 0));
            } else {
                const int w = 640 + (i % 7) * 160;
                const int h = 360 + (i % 7) * 90;
                QVERIFY(surface.synchronizeRendererForTest(&renderer, params, w, h));
            }
        }

        QCOMPARE(renderer.resourceCounters().contextsCreated.load(), 1);
        QCOMPARE(renderer.resourceCounters().contextsDestroyed.load(), 0);

        renderer.releaseOpenGL();
        QVERIFY(renderer.resourceCounters().assertAllZero("resizeStorm"));
    }

    void allThreeShutdownPathsEndWithZeroCounters() {
        const OpenGLInitParams params{&dummyProcAddress, nullptr};

        // 1. Window close path
        {
            ManualDispatcher dispatcher;
            MpvEngine engine(MpvEngineConfig{
                .vo = "null",
                .ao = "null",
                .allowNetwork = false,
                .dispatchFn =
                    [&dispatcher](std::function<void()> fn) { dispatcher.post(std::move(fn)); },
            });
            QVERIFY(engine.isInitialized());
            FakeVideoRenderer renderer;
            PlaybackViewModel vm;
            vm.setVideoRenderer(&renderer);
            {
                VideoSurface surface;
                surface.setViewModel(&vm);
                QVERIFY(surface.synchronizeRendererForTest(&renderer, params, 800, 600));
                renderer.releaseOpenGL();
            }
            QVERIFY(renderer.resourceCounters().assertAllZero("window_close"));
            engine.shutdown();
        }

        // 2. App quit path
        {
            ManualDispatcher dispatcher;
            MpvEngine engine(MpvEngineConfig{
                .vo = "null",
                .ao = "null",
                .allowNetwork = false,
                .dispatchFn =
                    [&dispatcher](std::function<void()> fn) { dispatcher.post(std::move(fn)); },
            });
            FakeNullFs fs;
            NullLogger logger;
            PlaybackService service(engine, dispatcher, fs, logger);
            PlaybackViewModel vm(&service, &dispatcher);
            FakeVideoRenderer renderer;
            vm.setVideoRenderer(&renderer);
            VideoSurface surface;
            surface.setViewModel(&vm);
            QVERIFY(surface.synchronizeRendererForTest(&renderer, params, 1024, 576));

            vm.setVideoRenderer(nullptr);
            renderer.releaseOpenGL();
            QVERIFY(renderer.resourceCounters().assertAllZero("app_quit"));
            engine.shutdown();
        }

        // 3. Engine failure path
        {
            ManualDispatcher dispatcher;
            MpvEngine engine(MpvEngineConfig{
                .vo = "null",
                .ao = "null",
                .allowNetwork = false,
                .dispatchFn =
                    [&dispatcher](std::function<void()> fn) { dispatcher.post(std::move(fn)); },
            });
            FakeNullFs fs;
            NullLogger logger;
            PlaybackService service(engine, dispatcher, fs, logger);
            PlaybackViewModel vm(&service, &dispatcher);
            FakeVideoRenderer renderer;
            vm.setVideoRenderer(&renderer);
            VideoSurface surface;
            surface.setViewModel(&vm);
            QVERIFY(surface.synchronizeRendererForTest(&renderer, params, 640, 480));

            bool failed = false;
            service.open(
                PlaybackOpenRequest{
                    MediaLocator::fromLocalPath("/nonexistent/missing_media.mp4").value()},
                [&](Result<void> r) { failed = r.isErr(); });
            dispatcher.pumpAll();
            QVERIFY(failed);

            renderer.releaseOpenGL();
            QVERIFY(renderer.resourceCounters().assertAllZero("engine_failure"));
            engine.shutdown();
        }
    }

    void surfaceLossRecoversAndReportsErrorCleanly() {
        FakeVideoRenderer renderer;
        PlaybackViewModel vm;
        vm.setVideoRenderer(&renderer);
        VideoSurface surface;
        surface.setViewModel(&vm);

        const OpenGLInitParams params{&dummyProcAddress, nullptr};
        QVERIFY(surface.synchronizeRendererForTest(&renderer, params, 1280, 720));
        QVERIFY(surface.videoReady());

        // Simulated surface loss -> recovery succeeds
        surface.handleSurfaceLoss();
        QVERIFY(!surface.videoReady());
        QCOMPARE(surface.surfaceNotice(), QStringLiteral("notice.video.surface_lost_recovering"));
        QCOMPARE(vm.surfaceNotice(), QStringLiteral("notice.video.surface_lost_recovering"));

        QVERIFY(surface.synchronizeRendererForTest(&renderer, params, 1280, 720));
        QVERIFY(surface.videoReady());
        QCOMPARE(surface.surfaceNotice(), QStringLiteral("notice.video.surface_recovered"));
        QCOMPARE(vm.surfaceNotice(), QStringLiteral("notice.video.surface_recovered"));

        // Simulated surface loss -> recovery fails cleanly without crash
        surface.handleSurfaceLoss();
        renderer.failNextInit = true;
        QVERIFY(!surface.synchronizeRendererForTest(&renderer, params, 1280, 720));
        QVERIFY(!surface.videoReady());
        QVERIFY(!surface.renderError().isEmpty());
        QCOMPARE(surface.surfaceNotice(), QStringLiteral("error.video.surface_lost"));

        renderer.releaseOpenGL();
        QVERIFY(renderer.resourceCounters().assertAllZero("surface_loss"));
    }
};

QTEST_MAIN(RenderLifecycleTests)
#include "test_render_lifecycle.moc"
