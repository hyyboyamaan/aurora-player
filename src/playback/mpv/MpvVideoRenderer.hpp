#pragma once

#include "aurora/playback/IVideoRenderer.hpp"

#include <atomic>
#include <functional>
#include <mutex>

struct mpv_handle;
struct mpv_render_context;

namespace aurora::playback::mpv {

/// libmpv OpenGL render context adapter.
/// Lifecycle rule: created AFTER mpv_initialize() succeeds and MUST be released
/// via releaseOpenGL() (calling mpv_render_context_free) BEFORE mpv_terminate_destroy().
class MpvVideoRenderer final : public IVideoRenderer {
  public:
    explicit MpvVideoRenderer(mpv_handle* handle) noexcept;
    ~MpvVideoRenderer() override;

    MpvVideoRenderer(const MpvVideoRenderer&) = delete;
    MpvVideoRenderer& operator=(const MpvVideoRenderer&) = delete;

    domain::errors::Result<void> initializeOpenGL(const OpenGLInitParams& params) override;
    void setUpdateCallback(std::function<void()> onFrameAvailable) override;
    bool update() override;
    domain::errors::Result<void> renderOpenGL(const RenderTargetFbo& target) override;
    void reportSwap() noexcept override;
    void releaseOpenGL() noexcept override;
    [[nodiscard]] bool isInitialized() const noexcept override;

    [[nodiscard]] RenderResourceCounters& resourceCounters() noexcept override {
        return counters_;
    }
    [[nodiscard]] const RenderResourceCounters& resourceCounters() const noexcept override {
        return counters_;
    }

    void detachHandle() noexcept;

  private:
    static void onMpvUpdate(void* ctx) noexcept;

    mpv_handle* handle_{nullptr};
    mpv_render_context* renderCtx_{nullptr};
    mutable std::mutex callbackMutex_{};
    std::function<void()> onFrameAvailable_{};
    std::atomic<bool> initialized_{false};
    RenderResourceCounters counters_{};
};

} // namespace aurora::playback::mpv
