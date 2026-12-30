#include "aurora/app/WindowModeModel.hpp"

namespace aurora::app {

WindowModeModel::WindowModeModel() = default;

WindowGeometryRect WindowModeModel::activeGeometry() const noexcept {
    switch (mode_) {
    case DesktopWindowMode::Normal:
        return normalRect_;
    case DesktopWindowMode::Borderless:
        return borderlessRect_;
    case DesktopWindowMode::MiniPlayer:
        return miniPlayerRect_;
    }
    return normalRect_;
}

void WindowModeModel::setMode(DesktopWindowMode mode, std::int64_t currentPlaybackPosMs) {
    if (mode_ == mode) {
        return;
    }
    mode_ = mode;
    // Flag change may recreate native surface; release old before allocating new cleanly.
    ++counters_.releases;
    ++counters_.allocations;
    counters_.preservedPositionMs = currentPlaybackPosMs;
}

void WindowModeModel::setAlwaysOnTop(bool onTop, std::int64_t currentPlaybackPosMs) {
    if (alwaysOnTop_ == onTop) {
        return;
    }
    alwaysOnTop_ = onTop;
    ++counters_.releases;
    ++counters_.allocations;
    counters_.preservedPositionMs = currentPlaybackPosMs;
}

bool WindowModeModel::updateGeometryForMode(DesktopWindowMode mode,
                                            const WindowGeometryRect& rect) {
    if (!rect.isValid()) {
        return false;
    }
    switch (mode) {
    case DesktopWindowMode::Normal:
        normalRect_ = rect;
        return true;
    case DesktopWindowMode::Borderless:
        borderlessRect_ = rect;
        return true;
    case DesktopWindowMode::MiniPlayer:
        miniPlayerRect_ = rect;
        return true;
    }
    return false;
}

std::string WindowModeModel::platformAlwaysOnTopNote(std::string_view platform) {
    if (platform == "windows") {
        return "Supported via Qt::WindowStaysOnTopHint (tested on Windows).";
    }
    if (platform == "wayland") {
        return "Unsupported/unreliable on Wayland compositors (Qt 6.12 limitation).";
    }
    if (platform == "x11") {
        return "Supported via EWMH _NET_WM_STATE_ABOVE (untested locally).";
    }
    return "Untested on this platform.";
}

} // namespace aurora::app
