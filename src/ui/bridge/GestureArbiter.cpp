#include "aurora/ui/bridge/GestureArbiter.hpp"

#include <algorithm>
#include <cmath>

namespace aurora::ui::bridge {

GestureArbiter::GestureArbiter(QObject* parent) : QObject(parent) {}

void GestureArbiter::setSeekEnabled(bool enabled) {
    if (seekEnabled_ != enabled) {
        seekEnabled_ = enabled;
        emit configChanged();
    }
}

void GestureArbiter::setVolumeEnabled(bool enabled) {
    if (volumeEnabled_ != enabled) {
        volumeEnabled_ = enabled;
        emit configChanged();
    }
}

void GestureArbiter::setBrightnessEnabled(bool enabled) {
    if (brightnessEnabled_ != enabled) {
        brightnessEnabled_ = enabled;
        emit configChanged();
    }
}

void GestureArbiter::setDoubleTapEnabled(bool enabled) {
    if (doubleTapEnabled_ != enabled) {
        doubleTapEnabled_ = enabled;
        emit configChanged();
    }
}

void GestureArbiter::setLongPressSpeedEnabled(bool enabled) {
    if (longPressSpeedEnabled_ != enabled) {
        longPressSpeedEnabled_ = enabled;
        emit configChanged();
    }
}

void GestureArbiter::setViewportSize(double width, double height) {
    viewportWidth_ = std::max(1.0, width);
    viewportHeight_ = std::max(1.0, height);
}

void GestureArbiter::setEdgeDeadZonePx(double px) {
    deadZonePx_ = std::max(0.0, px);
}

void GestureArbiter::setConflictActive(bool listScrolling, bool pinchZooming) {
    listScrolling_ = listScrolling;
    pinchZooming_ = pinchZooming;
    if ((listScrolling_ || pinchZooming_) && dragging_) {
        endDrag();
    }
}

bool GestureArbiter::isInDeadZone(double x, double y) const noexcept {
    return x < deadZonePx_ || x > (viewportWidth_ - deadZonePx_) || y < deadZonePx_ ||
           y > (viewportHeight_ - deadZonePx_);
}

void GestureArbiter::setHud(const QString& label, double value, bool visible) {
    hudLabel_ = label;
    hudValue_ = value;
    hudVisible_ = visible;
    emit hudChanged();
}

bool GestureArbiter::beginDrag(double startX, double startY, int touchCount) {
    if (touchCount != 1 || listScrolling_ || pinchZooming_ || isInDeadZone(startX, startY)) {
        return false;
    }
    dragging_ = true;
    startX_ = startX;
    startY_ = startY;
    lastX_ = startX;
    lastY_ = startY;
    activeGesture_ = QStringLiteral("pending");
    emit gestureChanged();
    return true;
}

QString GestureArbiter::updateDrag(double curX, double curY) {
    if (!dragging_ || listScrolling_ || pinchZooming_) {
        return QStringLiteral("none");
    }
    constexpr double kSlopPx = 12.0;
    const double totalDx = curX - startX_;
    const double totalDy = curY - startY_;
    if (activeGesture_ == QLatin1String("pending")) {
        if (std::abs(totalDx) < kSlopPx && std::abs(totalDy) < kSlopPx) {
            return activeGesture_;
        }
        if (std::abs(totalDx) >= std::abs(totalDy)) {
            if (!seekEnabled_) {
                endDrag();
                return QStringLiteral("none");
            }
            activeGesture_ = QStringLiteral("seek");
        } else if (startX_ >= viewportWidth_ * 0.5) {
            if (!volumeEnabled_) {
                endDrag();
                return QStringLiteral("none");
            }
            activeGesture_ = QStringLiteral("volume");
        } else {
            if (!brightnessEnabled_) {
                endDrag();
                return QStringLiteral("none");
            }
            activeGesture_ = QStringLiteral("brightness");
        }
        emit gestureChanged();
    }

    const double stepDx = curX - lastX_;
    const double stepDy = curY - lastY_;
    lastX_ = curX;
    lastY_ = curY;

    if (activeGesture_ == QLatin1String("seek")) {
        const double deltaSec = (stepDx / viewportWidth_) * 90.0;
        emit seekRequested(deltaSec);
        setHud(QStringLiteral("Seek"), (totalDx / viewportWidth_) * 90.0, true);
    } else if (activeGesture_ == QLatin1String("volume")) {
        const double delta = -stepDy / (viewportHeight_ * 0.6);
        emit volumeRequested(delta);
        setHud(QStringLiteral("Volume"), delta, true);
    } else if (activeGesture_ == QLatin1String("brightness")) {
        const double delta = -stepDy / (viewportHeight_ * 0.6);
        emit brightnessRequested(delta);
        setHud(QStringLiteral("Brightness"), delta, true);
    }
    return activeGesture_;
}

void GestureArbiter::endDrag() {
    dragging_ = false;
    activeGesture_ = QStringLiteral("none");
    emit gestureChanged();
    setHud(QString(), 0.0, false);
}

QString GestureArbiter::handleDoubleTap(double x) {
    if (!doubleTapEnabled_ || listScrolling_ || pinchZooming_) {
        return QStringLiteral("none");
    }
    const int dir = (x < viewportWidth_ * 0.5) ? -1 : 1;
    emit skipRequested(dir);
    setHud(dir < 0 ? QStringLiteral("Skip Back") : QStringLiteral("Skip Forward"),
           static_cast<double>(dir), true);
    return dir < 0 ? QStringLiteral("skip_back") : QStringLiteral("skip_forward");
}

bool GestureArbiter::handleSingleTap() {
    if (listScrolling_ || pinchZooming_) {
        return false;
    }
    emit controlsToggleRequested();
    return true;
}

bool GestureArbiter::beginLongPress() {
    if (!longPressSpeedEnabled_ || listScrolling_ || pinchZooming_) {
        return false;
    }
    longPressActive_ = true;
    emit speedBoostChanged(true);
    setHud(QStringLiteral("2.0x Speed"), 2.0, true);
    return true;
}

void GestureArbiter::endLongPress() {
    if (longPressActive_) {
        longPressActive_ = false;
        emit speedBoostChanged(false);
        setHud(QString(), 0.0, false);
    }
}

} // namespace aurora::ui::bridge
