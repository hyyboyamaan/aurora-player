#include "aurora/platform/AndroidSurfaceController.hpp"

namespace aurora::platform {

AndroidSurfaceDecision
AndroidSurfaceController::onSurfaceCreated(const AndroidSurfaceMetrics& metrics) noexcept {
    AndroidSurfaceDecision d;
    if (!metrics.surfaceAvailable || metrics.widthPx <= 0 || metrics.heightPx <= 0) {
        return d;
    }
    attached_ = true;
    ++cycles_;
    d.attachRenderContext = true;
    if (frameRateMatching_ && apiLevel_ >= 30 && metrics.videoFps > 0.0) {
        d.applyFrameRateHint = true;
        d.requestedFrameRateHz = metrics.videoFps;
    }
    // SDR-only in Slice 069; HDR deferred to Slice 102.
    d.hdrActive = false;
    return d;
}

AndroidSurfaceDecision AndroidSurfaceController::onSurfaceDestroyed() noexcept {
    AndroidSurfaceDecision d;
    if (attached_) {
        attached_ = false;
        d.detachRenderContext = true;
    }
    return d;
}

} // namespace aurora::platform
