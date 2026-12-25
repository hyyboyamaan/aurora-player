#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace aurora::ui::bridge {

class GestureArbiter : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool seekEnabled READ seekEnabled WRITE setSeekEnabled NOTIFY configChanged)
    Q_PROPERTY(bool volumeEnabled READ volumeEnabled WRITE setVolumeEnabled NOTIFY configChanged)
    Q_PROPERTY(bool brightnessEnabled READ brightnessEnabled WRITE setBrightnessEnabled NOTIFY
                   configChanged)
    Q_PROPERTY(
        bool doubleTapEnabled READ doubleTapEnabled WRITE setDoubleTapEnabled NOTIFY configChanged)
    Q_PROPERTY(bool longPressSpeedEnabled READ longPressSpeedEnabled WRITE setLongPressSpeedEnabled
                   NOTIFY configChanged)
    Q_PROPERTY(QString activeGesture READ activeGesture NOTIFY gestureChanged)
    Q_PROPERTY(QString hudLabel READ hudLabel NOTIFY hudChanged)
    Q_PROPERTY(double hudValue READ hudValue NOTIFY hudChanged)
    Q_PROPERTY(bool hudVisible READ hudVisible NOTIFY hudChanged)

  public:
    explicit GestureArbiter(QObject* parent = nullptr);

    [[nodiscard]] bool seekEnabled() const noexcept {
        return seekEnabled_;
    }
    void setSeekEnabled(bool enabled);
    [[nodiscard]] bool volumeEnabled() const noexcept {
        return volumeEnabled_;
    }
    void setVolumeEnabled(bool enabled);
    [[nodiscard]] bool brightnessEnabled() const noexcept {
        return brightnessEnabled_;
    }
    void setBrightnessEnabled(bool enabled);
    [[nodiscard]] bool doubleTapEnabled() const noexcept {
        return doubleTapEnabled_;
    }
    void setDoubleTapEnabled(bool enabled);
    [[nodiscard]] bool longPressSpeedEnabled() const noexcept {
        return longPressSpeedEnabled_;
    }
    void setLongPressSpeedEnabled(bool enabled);

    [[nodiscard]] QString activeGesture() const {
        return activeGesture_;
    }
    [[nodiscard]] QString hudLabel() const {
        return hudLabel_;
    }
    [[nodiscard]] double hudValue() const noexcept {
        return hudValue_;
    }
    [[nodiscard]] bool hudVisible() const noexcept {
        return hudVisible_;
    }

    Q_INVOKABLE void setViewportSize(double width, double height);
    Q_INVOKABLE void setEdgeDeadZonePx(double px);
    Q_INVOKABLE void setConflictActive(bool listScrolling, bool pinchZooming);

    Q_INVOKABLE bool beginDrag(double startX, double startY, int touchCount);
    Q_INVOKABLE QString updateDrag(double curX, double curY);
    Q_INVOKABLE void endDrag();

    Q_INVOKABLE QString handleDoubleTap(double x);
    Q_INVOKABLE bool handleSingleTap();
    Q_INVOKABLE bool beginLongPress();
    Q_INVOKABLE void endLongPress();

  signals:
    void configChanged();
    void gestureChanged();
    void hudChanged();
    void seekRequested(double deltaSeconds);
    void volumeRequested(double delta01);
    void brightnessRequested(double delta01);
    void skipRequested(int direction);
    void controlsToggleRequested();
    void speedBoostChanged(bool active);

  private:
    bool isInDeadZone(double x, double y) const noexcept;
    void setHud(const QString& label, double value, bool visible);

    bool seekEnabled_{true};
    bool volumeEnabled_{true};
    bool brightnessEnabled_{true};
    bool doubleTapEnabled_{true};
    bool longPressSpeedEnabled_{true};

    double viewportWidth_{1280.0};
    double viewportHeight_{720.0};
    double deadZonePx_{28.0};
    bool listScrolling_{false};
    bool pinchZooming_{false};

    bool dragging_{false};
    double startX_{0.0};
    double startY_{0.0};
    double lastX_{0.0};
    double lastY_{0.0};
    QString activeGesture_{QStringLiteral("none")};
    QString hudLabel_;
    double hudValue_{0.0};
    bool hudVisible_{false};
    bool longPressActive_{false};
};

} // namespace aurora::ui::bridge
