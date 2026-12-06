#pragma once

#include "aurora/ui/bridge/PlaybackViewModel.hpp"

#include <QQuickFramebufferObject>
#include <QQuickWindow>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace aurora::ui::bridge {

/// QML-exposed video surface item driven solely by PlaybackViewModel.
/// QML never touches libmpv or IPlaybackEngine directly.
class VideoSurface : public QQuickFramebufferObject {
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(aurora::ui::bridge::PlaybackViewModel* viewModel READ viewModel WRITE setViewModel
                   NOTIFY viewModelChanged)
    Q_PROPERTY(bool videoReady READ videoReady NOTIFY videoReadyChanged)
    Q_PROPERTY(QString renderError READ renderError NOTIFY renderErrorChanged)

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

    [[nodiscard]] aurora::playback::IVideoRenderer* activeRenderer() const noexcept;
    void notifyRenderReady(bool ready);
    void notifyRenderError(const QString& message);

    Renderer* createRenderer() const override;

  signals:
    void viewModelChanged();
    void videoReadyChanged();
    void renderErrorChanged();

  private slots:
    void onWindowChanged(QQuickWindow* window);
    void onSceneGraphInvalidated();

  private:
    PlaybackViewModel* viewModel_{nullptr};
    QQuickWindow* connectedWindow_{nullptr};
    bool videoReady_{false};
    QString renderError_{};
};

} // namespace aurora::ui::bridge
