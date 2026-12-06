#include "aurora/ui/bridge/VideoSurface.hpp"

#include <QMetaObject>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFramebufferObjectFormat>
#include <QOpenGLFunctions>
#include <QPointer>
#include <QQuickOpenGLUtils>
#include <QQuickWindow>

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
        // Runs on the Qt Quick render thread: free mpv_render_context before MpvEngine::shutdown().
        if (renderer_ != nullptr) {
            renderer_->setUpdateCallback({});
            renderer_->releaseOpenGL();
        }
    }

    QOpenGLFramebufferObject* createFramebufferObject(const QSize& size) override {
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::NoAttachment);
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
                renderer_->setUpdateCallback({});
                renderer_->releaseOpenGL();
            }
            renderer_ = nextRenderer;
            initAttempted_ = false;
            initFailed_ = false;
        }

        if (renderer_ == nullptr || zeroSize_) {
            return;
        }

        if (!renderer_->isInitialized() && !initFailed_) {
            initAttempted_ = true;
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
                        }
                    },
                    Qt::QueuedConnection
                );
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
                Qt::QueuedConnection
            );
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
            (void)renderer_->renderOpenGL(target);
            renderer_->reportSwap();
        }
        QQuickOpenGLUtils::resetOpenGLState();
    }

private:
    QPointer<VideoSurface> surface_{};
    QQuickWindow* window_{nullptr};
    aurora::playback::IVideoRenderer* renderer_{nullptr};
    bool zeroSize_{false};
    bool initAttempted_{false};
    bool initFailed_{false};
};

} // namespace

VideoSurface::VideoSurface(QQuickItem* parent) : QQuickFramebufferObject(parent) {
    setMirrorVertically(true);
    connect(this, &QQuickItem::windowChanged, this, &VideoSurface::onWindowChanged);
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
}

void VideoSurface::notifyRenderError(const QString& message) {
    if (renderError_ != message) {
        renderError_ = message;
        emit renderErrorChanged();
    }
}

QQuickFramebufferObject::Renderer* VideoSurface::createRenderer() const {
    return new VideoSurfaceRenderer(const_cast<VideoSurface*>(this));
}

void VideoSurface::onWindowChanged(QQuickWindow* window) {
    if (connectedWindow_ == window) {
        return;
    }
    if (connectedWindow_ != nullptr) {
        disconnect(connectedWindow_, &QQuickWindow::sceneGraphInvalidated,
                   this, &VideoSurface::onSceneGraphInvalidated);
    }
    connectedWindow_ = window;
    if (connectedWindow_ != nullptr) {
        connect(connectedWindow_, &QQuickWindow::sceneGraphInvalidated,
                this, &VideoSurface::onSceneGraphInvalidated, Qt::DirectConnection);
    }
}

void VideoSurface::onSceneGraphInvalidated() {
    // Runs on the render thread on context loss/shutdown: release mpv_render_context.
    if (auto* renderer = activeRenderer()) {
        renderer->setUpdateCallback({});
        renderer->releaseOpenGL();
    }
}

} // namespace aurora::ui::bridge
