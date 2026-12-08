#include "aurora/ui/bridge/VideoSurface.hpp"

#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QOpenGLFunctions>
#include <QPointer>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>
#include <QScreen>
#include <cmath>

namespace aurora::ui::bridge {

namespace {

void* qtGetProcAddress(void* /*ctx*/, const char* name) {
    QOpenGLContext* glCtx = QOpenGLContext::currentContext();
    if (glCtx == nullptr || name == nullptr) {
        return nullptr;
    }
    return reinterpret_cast<void*>(glCtx->getProcAddress(QByteArray(name)));
}

class VideoSurfaceRenderer final : public QQuickFramebufferObject::Renderer {
  public:
    explicit VideoSurfaceRenderer(VideoSurface* surface) : surface_(surface) {}

    ~VideoSurfaceRenderer() override {
        // Runs on the Qt Quick render thread: release the video renderer before engine shutdown.
        if (renderer_ != nullptr) {
            if (hasFbo_) {
                renderer_->resourceCounters().framebuffersDestroyed.fetch_add(
                    1, std::memory_order_acq_rel);
                hasFbo_ = false;
            }
            renderer_->setUpdateCallback({});
            renderer_->releaseOpenGL();
        }
    }

    QOpenGLFramebufferObject* createFramebufferObject(const QSize& size) override {
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::NoAttachment);
        if (renderer_ != nullptr) {
            if (hasFbo_) {
                renderer_->resourceCounters().framebuffersDestroyed.fetch_add(
                    1, std::memory_order_acq_rel);
            }
            renderer_->resourceCounters().framebuffersCreated.fetch_add(1,
                                                                        std::memory_order_acq_rel);
            hasFbo_ = true;
        }
        if (size.width() <= 0 || size.height() <= 0) {
            zeroSize_ = true;
            return new QOpenGLFramebufferObject(QSize(1, 1), format);
        }
        zeroSize_ = false;
        return new QOpenGLFramebufferObject(size, format);
    }

    void synchronize(QQuickFramebufferObject* item) override {
        auto* surface = static_cast<VideoSurface*>(item);
        surface_ = surface;
        window_ = surface ? surface->window() : nullptr;

        if (surface == nullptr) {
            return;
        }
        zeroSize_ = (surface->width() <= 0.0 || surface->height() <= 0.0);

        aurora::playback::IVideoRenderer* nextRenderer = surface->activeRenderer();
        if (nextRenderer != renderer_) {
            if (renderer_ != nullptr) {
                if (hasFbo_) {
                    renderer_->resourceCounters().framebuffersDestroyed.fetch_add(
                        1, std::memory_order_acq_rel);
                    hasFbo_ = false;
                }
                renderer_->setUpdateCallback({});
                renderer_->releaseOpenGL();
            }
            renderer_ = nextRenderer;
            initFailed_ = false;
        }

        // Keep existing render context alive across zero-size (minimize) and rapid resize.
        if (renderer_ == nullptr || zeroSize_) {
            return;
        }

        if (!renderer_->isInitialized() && !initFailed_) {
            aurora::playback::OpenGLInitParams params{
                &qtGetProcAddress,
                nullptr,
            };
            const auto res = renderer_->initializeOpenGL(params);
            if (res.isErr()) {
                initFailed_ = true;
                const QString msg = QString::fromStdString(res.error().diagnosticDetail);
                QMetaObject::invokeMethod(
                    surface,
                    [weak = QPointer<VideoSurface>(surface), msg]() {
                        if (weak) {
                            weak->notifyRenderReady(false);
                            weak->notifyRenderError(msg);
                            weak->notifySurfaceNotice(QStringLiteral("error.video.surface_lost"));
                        }
                    },
                    Qt::QueuedConnection);
                return;
            }

            renderer_->setUpdateCallback([weak = QPointer<VideoSurface>(surface)]() {
                if (weak) {
                    QMetaObject::invokeMethod(weak.data(), "update", Qt::QueuedConnection);
                }
            });
            QMetaObject::invokeMethod(
                surface,
                [weak = QPointer<VideoSurface>(surface)]() {
                    if (weak) {
                        weak->notifyRenderReady(true);
                        weak->notifyRenderError(QString{});
                    }
                },
                Qt::QueuedConnection);
        }
    }

    void render() override {
        if (zeroSize_ || renderer_ == nullptr || !renderer_->isInitialized()) {
            if (auto* glCtx = QOpenGLContext::currentContext()) {
                if (auto* fn = glCtx->functions()) {
                    fn->glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
                    fn->glClear(GL_COLOR_BUFFER_BIT);
                }
            }
            return;
        }

        (void)renderer_->update();
        const auto* fbo = framebufferObject();
        if (fbo != nullptr && fbo->width() > 0 && fbo->height() > 0) {
            aurora::playback::RenderTargetFbo target{
                .fbo = static_cast<int>(fbo->handle()),
                .width = fbo->width(),
                .height = fbo->height(),
                .internalFormat = 0,
                .flipY = false,
            };
            if (renderer_->renderOpenGL(target).isOk() && surface_) {
                surface_->incrementRenderedFrameCount();
            }
            renderer_->reportSwap();
        }
        QQuickOpenGLUtils::resetOpenGLState();
    }

  private:
    QPointer<VideoSurface> surface_{};
    QQuickWindow* window_{nullptr};
    aurora::playback::IVideoRenderer* renderer_{nullptr};
    bool zeroSize_{false};
    bool initFailed_{false};
    bool hasFbo_{false};
};

} // namespace

VideoSurface::VideoSurface(QQuickItem* parent) : QQuickFramebufferObject(parent) {
    setMirrorVertically(false);
    connect(this, &QQuickItem::windowChanged, this, &VideoSurface::onWindowChanged);
    connect(this, &QQuickItem::widthChanged, this, &VideoSurface::syncDisplayMetrics);
    connect(this, &QQuickItem::heightChanged, this, &VideoSurface::syncDisplayMetrics);
}

VideoSurface::~VideoSurface() = default;

void VideoSurface::setViewModel(PlaybackViewModel* vm) {
    if (viewModel_ == vm) {
        return;
    }
    if (viewModel_ != nullptr) {
        disconnect(viewModel_, nullptr, this, nullptr);
    }
    viewModel_ = vm;
    if (viewModel_ != nullptr) {
        connect(viewModel_, &PlaybackViewModel::videoRendererChanged, this, &QQuickItem::update);
    }
    emit viewModelChanged();
    syncDisplayMetrics();
    update();
}

aurora::playback::IVideoRenderer* VideoSurface::activeRenderer() const noexcept {
    return (viewModel_ != nullptr) ? viewModel_->videoRenderer() : nullptr;
}

void VideoSurface::notifyRenderReady(bool ready) {
    if (videoReady_ != ready) {
        videoReady_ = ready;
        emit videoReadyChanged();
    }
    if (ready && surfaceLost_) {
        surfaceLost_ = false;
        notifySurfaceNotice(QStringLiteral("notice.video.surface_recovered"));
    }
}

void VideoSurface::notifyRenderError(const QString& message) {
    if (renderError_ != message) {
        renderError_ = message;
        emit renderErrorChanged();
    }
}

void VideoSurface::notifySurfaceNotice(const QString& notice) {
    if (surfaceNotice_ != notice) {
        surfaceNotice_ = notice;
        emit surfaceNoticeChanged();
    }
    if (viewModel_ != nullptr) {
        viewModel_->setSurfaceNotice(notice);
    }
}

void VideoSurface::handleSurfaceLoss() {
    if (auto* renderer = activeRenderer()) {
        renderer->setUpdateCallback({});
        renderer->releaseOpenGL();
    }
    surfaceLost_ = true;
    notifyRenderReady(false);
    notifySurfaceNotice(QStringLiteral("notice.video.surface_lost_recovering"));
}

bool VideoSurface::synchronizeRendererForTest(aurora::playback::IVideoRenderer* renderer,
                                              const aurora::playback::OpenGLInitParams& params,
                                              int width, int height) {
    if (renderer == nullptr || width <= 0 || height <= 0) {
        return false;
    }
    if (!renderer->isInitialized()) {
        const auto res = renderer->initializeOpenGL(params);
        if (res.isErr()) {
            notifyRenderReady(false);
            notifyRenderError(QString::fromStdString(res.error().diagnosticDetail));
            notifySurfaceNotice(QStringLiteral("error.video.surface_lost"));
            return false;
        }
        notifyRenderReady(true);
        notifyRenderError(QString{});
    }
    return true;
}

QQuickFramebufferObject::Renderer* VideoSurface::createRenderer() const {
    return new VideoSurfaceRenderer(const_cast<VideoSurface*>(this));
}

void VideoSurface::onWindowChanged(QQuickWindow* window) {
    if (connectedWindow_ == window) {
        return;
    }
    if (connectedWindow_ != nullptr) {
        disconnect(connectedWindow_, &QQuickWindow::sceneGraphInvalidated, this,
                   &VideoSurface::onSceneGraphInvalidated);
        disconnect(connectedWindow_, &QWindow::screenChanged, this, &VideoSurface::onScreenChanged);
    }
    connectedWindow_ = window;
    if (connectedWindow_ != nullptr) {
        connect(connectedWindow_, &QQuickWindow::sceneGraphInvalidated, this,
                &VideoSurface::onSceneGraphInvalidated, Qt::DirectConnection);
        connect(connectedWindow_, &QWindow::screenChanged, this, &VideoSurface::onScreenChanged);
        onScreenChanged(connectedWindow_->screen());
    } else {
        onScreenChanged(nullptr);
    }
}

void VideoSurface::onScreenChanged(QScreen* screen) {
    if (connectedScreen_ != screen) {
        if (connectedScreen_ != nullptr) {
            disconnect(connectedScreen_, &QScreen::physicalDotsPerInchChanged, this,
                       &VideoSurface::syncDisplayMetrics);
            disconnect(connectedScreen_, &QScreen::refreshRateChanged, this,
                       &VideoSurface::syncDisplayMetrics);
        }
        connectedScreen_ = screen;
        if (connectedScreen_ != nullptr) {
            connect(connectedScreen_, &QScreen::physicalDotsPerInchChanged, this,
                    &VideoSurface::syncDisplayMetrics);
            connect(connectedScreen_, &QScreen::refreshRateChanged, this,
                    &VideoSurface::syncDisplayMetrics);
        }
    }
    syncDisplayMetrics();
    update();
}

void VideoSurface::syncDisplayMetrics() {
    const qreal nextDpr =
        (connectedWindow_ != nullptr && connectedWindow_->effectiveDevicePixelRatio() > 0.0)
            ? connectedWindow_->effectiveDevicePixelRatio()
            : 1.0;
    const QSize nextPhysicalSize(std::max(0, static_cast<int>(std::lround(width() * nextDpr))),
                                 std::max(0, static_cast<int>(std::lround(height() * nextDpr))));

    const bool dprChanged = std::abs(devicePixelRatio_ - nextDpr) > 0.001;
    const bool sizeChanged = (physicalPixelSize_ != nextPhysicalSize);
    if (dprChanged || sizeChanged) {
        devicePixelRatio_ = nextDpr;
        physicalPixelSize_ = nextPhysicalSize;
        emit displayMetricsChanged();
    }
    if (dprChanged) {
        update();
    }
    if (viewModel_ != nullptr && connectedScreen_ != nullptr &&
        connectedScreen_->refreshRate() >= 10.0) {
        viewModel_->setDisplayRefreshRateHz(connectedScreen_->refreshRate());
    }
}

void VideoSurface::onSceneGraphInvalidated() {
    // Runs on the render thread on context loss/shutdown: release the video renderer.
    if (auto* renderer = activeRenderer()) {
        renderer->setUpdateCallback({});
        renderer->releaseOpenGL();
    }
    surfaceLost_ = true;
    QMetaObject::invokeMethod(
        this,
        [weak = QPointer<VideoSurface>(this)]() {
            if (weak) {
                weak->notifyRenderReady(false);
                weak->notifySurfaceNotice(QStringLiteral("notice.video.surface_lost_recovering"));
            }
        },
        Qt::QueuedConnection);
}

} // namespace aurora::ui::bridge
