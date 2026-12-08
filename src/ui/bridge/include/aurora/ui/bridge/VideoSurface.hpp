#pragma once

#include "aurora/ui/bridge/PlaybackViewModel.hpp"

#include <QQuickFramebufferObject>
#include <QQuickWindow>
#include <QScreen>
#include <QSize>
#include <QString>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <cstdint>

namespace aurora::ui::bridge {

/// QML-exposed video surface item driven solely by PlaybackViewModel.
/// QML never touches backend playback engines directly.
class VideoSurface : public QQuickFramebufferObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(aurora::ui::bridge::PlaybackViewModel* viewModel READ viewModel WRITE setViewModel
                   NOTIFY viewModelChanged)
    Q_PROPERTY(bool videoReady READ videoReady NOTIFY videoReadyChanged)
    Q_PROPERTY(QString renderError READ renderError NOTIFY renderErrorChanged)
    Q_PROPERTY(QString surfaceNotice READ surfaceNotice NOTIFY surfaceNoticeChanged)
    Q_PROPERTY(qreal devicePixelRatio READ devicePixelRatio NOTIFY displayMetricsChanged)
    Q_PROPERTY(QSize physicalPixelSize READ physicalPixelSize NOTIFY displayMetricsChanged)

  public:
    explicit VideoSurface(QQuickItem* parent = nullptr);
    ~VideoSurface() override;

    [[nodiscard]] PlaybackViewModel* viewModel() const noexcept {
        return viewModel_;
    }
    void setViewModel(PlaybackViewModel* vm);

    [[nodiscard]] bool videoReady() const noexcept {
        return videoReady_;
    }
    [[nodiscard]] QString renderError() const noexcept {
        return renderError_;
    }
    [[nodiscard]] QString surfaceNotice() const noexcept {
        return surfaceNotice_;
    }
    [[nodiscard]] qreal devicePixelRatio() const noexcept {
        return devicePixelRatio_;
    }
    [[nodiscard]] QSize physicalPixelSize() const noexcept {
        return physicalPixelSize_;
    }
    [[nodiscard]] std::uint64_t renderedFrameCount() const noexcept {
        return renderedFrameCount_.load(std::memory_order_acquire);
    }
    void incrementRenderedFrameCount() noexcept {
        renderedFrameCount_.fetch_add(1, std::memory_order_acq_rel);
    }

    [[nodiscard]] aurora::playback::IVideoRenderer* activeRenderer() const noexcept;
    void notifyRenderReady(bool ready);
    void notifyRenderError(const QString& message);
    void notifySurfaceNotice(const QString& notice);

    /// Handles surface loss (GPU reset, display sleep, sceneGraphInvalidated) by releasing
    /// the render context and emitting a non-modal recovery notice.
    void handleSurfaceLoss();

    /// Headless lifecycle helper for testing resize/zero-size/surface-loss recovery
    /// against a fake IVideoRenderer without requiring a platform OpenGL context.
    bool synchronizeRendererForTest(aurora::playback::IVideoRenderer* renderer,
                                    const aurora::playback::OpenGLInitParams& params, int width,
                                    int height);

    Renderer* createRenderer() const override;

  signals:
    void viewModelChanged();
    void videoReadyChanged();
    void renderErrorChanged();
    void surfaceNoticeChanged();
    void displayMetricsChanged();

  private slots:
    void onWindowChanged(QQuickWindow* window);
    void onScreenChanged(QScreen* screen);
    void syncDisplayMetrics();
    void onSceneGraphInvalidated();

  private:
    PlaybackViewModel* viewModel_{nullptr};
    QQuickWindow* connectedWindow_{nullptr};
    QScreen* connectedScreen_{nullptr};
    qreal devicePixelRatio_{1.0};
    QSize physicalPixelSize_{0, 0};
    bool videoReady_{false};
    bool surfaceLost_{false};
    QString renderError_{};
    QString surfaceNotice_{};
    std::atomic<std::uint64_t> renderedFrameCount_{0};
};

} // namespace aurora::ui::bridge
