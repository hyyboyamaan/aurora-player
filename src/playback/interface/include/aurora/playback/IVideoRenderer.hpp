#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <atomic>
#include <cassert>
#include <cstdint>
#include <functional>
#include <iostream>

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

/// Shared accounting for render contexts, framebuffers, and textures.
/// Works identically for real OpenGL/libmpv renderers and headless fake renderers.
struct RenderResourceCounters {
    std::atomic<std::int64_t> contextsCreated{0};
    std::atomic<std::int64_t> contextsDestroyed{0};
    std::atomic<std::int64_t> framebuffersCreated{0};
    std::atomic<std::int64_t> framebuffersDestroyed{0};
    std::atomic<std::int64_t> texturesCreated{0};
    std::atomic<std::int64_t> texturesDestroyed{0};

    [[nodiscard]] std::int64_t activeContexts() const noexcept {
        return contextsCreated.load(std::memory_order_acquire) -
               contextsDestroyed.load(std::memory_order_acquire);
    }

    [[nodiscard]] std::int64_t activeFramebuffers() const noexcept {
        return framebuffersCreated.load(std::memory_order_acquire) -
               framebuffersDestroyed.load(std::memory_order_acquire);
    }

    [[nodiscard]] std::int64_t activeTextures() const noexcept {
        return texturesCreated.load(std::memory_order_acquire) -
               texturesDestroyed.load(std::memory_order_acquire);
    }

    [[nodiscard]] bool allZero() const noexcept {
        return activeContexts() == 0 && activeFramebuffers() == 0 && activeTextures() == 0;
    }

    bool assertAllZero(const char* label = "shutdown") const noexcept {
        const auto ctx = activeContexts();
        const auto fbo = activeFramebuffers();
        const auto tex = activeTextures();
        if (ctx != 0 || fbo != 0 || tex != 0) {
            std::cerr << "ERROR [render.lifecycle]: non-zero render resources at " << label
                      << " (contexts=" << ctx << ", fbos=" << fbo << ", textures=" << tex << ")\n";
            assert(false && "render resources leaked at shutdown");
            return false;
        }
        return true;
    }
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

    [[nodiscard]] virtual RenderResourceCounters& resourceCounters() noexcept = 0;
    [[nodiscard]] virtual const RenderResourceCounters& resourceCounters() const noexcept = 0;
};

} // namespace aurora::playback
