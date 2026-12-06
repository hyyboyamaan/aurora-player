#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <functional>

namespace aurora::playback {

struct OpenGLInitParams {
    void* (*getProcAddress)(void* ctx, const char* name){nullptr};
    void* getProcAddressCtx{nullptr};
};

struct RenderTargetFbo {
    int fbo{0};
    int width{0};
    int height{0};
    int internalFormat{0};
    bool flipY{true};
};

/// Backend-agnostic video surface renderer interface.
/// All OpenGL / render calls must run on the UI/render thread with the GL context current.
/// The render context must be released (releaseOpenGL) before engine shutdown destroys the core.
class IVideoRenderer {
  public:
    virtual ~IVideoRenderer() = default;

    virtual domain::errors::Result<void> initializeOpenGL(const OpenGLInitParams& params) = 0;
    virtual void setUpdateCallback(std::function<void()> onFrameAvailable) = 0;
    virtual bool update() = 0;
    virtual domain::errors::Result<void> renderOpenGL(const RenderTargetFbo& target) = 0;
    virtual void reportSwap() noexcept = 0;
    virtual void releaseOpenGL() noexcept = 0;
    [[nodiscard]] virtual bool isInitialized() const noexcept = 0;
};

} // namespace aurora::playback
