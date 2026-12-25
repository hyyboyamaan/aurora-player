#pragma once

#include <cstdint>

namespace aurora::platform {

struct AndroidSurfaceMetrics {
    int widthPx{0};
    int heightPx{0};
    double videoFps{0.0};
    bool surfaceAvailable{false};
    bool hdrSupported{false};
};

struct AndroidSurfaceDecision {
    bool attachRenderContext{false};
    bool detachRenderContext{false};
    bool applyFrameRateHint{false};
    double requestedFrameRateHz{0.0};
    bool hdrActive{false};
};

class AndroidSurfaceController {
  public:
    void setFrameRateMatchingEnabled(bool enabled) noexcept {
        frameRateMatching_ = enabled;
    }
    void setAndroidApiLevel(int apiLevel) noexcept {
        apiLevel_ = apiLevel;
    }

    [[nodiscard]] AndroidSurfaceDecision
    onSurfaceCreated(const AndroidSurfaceMetrics& metrics) noexcept;
    [[nodiscard]] AndroidSurfaceDecision onSurfaceDestroyed() noexcept;
    [[nodiscard]] bool isContextAttached() const noexcept {
        return attached_;
    }
    [[nodiscard]] int cycleCount() const noexcept {
        return cycles_;
    }

  private:
    bool frameRateMatching_{true};
    int apiLevel_{35};
    bool attached_{false};
    int cycles_{0};
};

} // namespace aurora::platform
