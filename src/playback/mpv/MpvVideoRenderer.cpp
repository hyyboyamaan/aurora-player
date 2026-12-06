#include "MpvVideoRenderer.hpp"

#include "MpvError.hpp"

#include <mpv/client.h>
#include <mpv/render.h>
#include <mpv/render_gl.h>

namespace aurora::playback::mpv {

MpvVideoRenderer::MpvVideoRenderer(mpv_handle* handle) noexcept : handle_(handle) {}

MpvVideoRenderer::~MpvVideoRenderer() {
    releaseOpenGL();
}

void MpvVideoRenderer::onMpvUpdate(void* ctx) noexcept {
    auto* self = static_cast<MpvVideoRenderer*>(ctx);
    if (self == nullptr) {
        return;
    }
    std::function<void()> cb;
    {
        std::lock_guard<std::mutex> lock(self->callbackMutex_);
        cb = self->onFrameAvailable_;
    }
    if (cb) {
        cb();
    }
}

domain::errors::Result<void> MpvVideoRenderer::initializeOpenGL(const OpenGLInitParams& params) {
    using domain::errors::ErrorCode;
    using domain::errors::makeError;
    using domain::errors::Result;

    if (handle_ == nullptr) {
        return Result<void>::err(
            makeError(ErrorCode::InternalInvalidState, "error.render.engine_not_ready",
                      "cannot create mpv render context without initialized mpv_handle"));
    }
    if (params.getProcAddress == nullptr) {
        return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                           "error.render.missing_proc_address",
                                           "OpenGL get_proc_address callback must not be null"));
    }

    if (renderCtx_ != nullptr) {
        releaseOpenGL();
    }

    mpv_opengl_init_params glParams{
        params.getProcAddress,
        params.getProcAddressCtx,
    };
    mpv_render_param createParams[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(MPV_RENDER_API_TYPE_OPENGL)},
        {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glParams},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };

    mpv_render_context* ctx = nullptr;
    const int rc = mpv_render_context_create(&ctx, handle_, createParams);
    if (rc < 0 || ctx == nullptr) {
        return Result<void>::err(translateMpvError(rc, "mpv_render_context_create"));
    }

    renderCtx_ = ctx;
    initialized_.store(true, std::memory_order_release);
    counters_.contextsCreated.fetch_add(1, std::memory_order_acq_rel);
    mpv_render_context_set_update_callback(renderCtx_, &MpvVideoRenderer::onMpvUpdate, this);
    return Result<void>::ok();
}

void MpvVideoRenderer::setUpdateCallback(std::function<void()> onFrameAvailable) {
    std::lock_guard<std::mutex> lock(callbackMutex_);
    onFrameAvailable_ = std::move(onFrameAvailable);
}

bool MpvVideoRenderer::update() {
    if (renderCtx_ == nullptr) {
        return false;
    }
    const std::uint64_t flags = mpv_render_context_update(renderCtx_);
    return (flags & MPV_RENDER_UPDATE_FRAME) != 0;
}

domain::errors::Result<void> MpvVideoRenderer::renderOpenGL(const RenderTargetFbo& target) {
    using domain::errors::ErrorCode;
    using domain::errors::makeError;
    using domain::errors::Result;

    if (renderCtx_ == nullptr) {
        return Result<void>::err(makeError(ErrorCode::InternalInvalidState,
                                           "error.render.context_not_initialized",
                                           "mpv_render_context is not initialized"));
    }
    if (target.width <= 0 || target.height <= 0) {
        return Result<void>::ok();
    }

    mpv_opengl_fbo fbo{
        target.fbo,
        target.width,
        target.height,
        target.internalFormat,
    };
    int flipY = target.flipY ? 1 : 0;
    mpv_render_param renderParams[] = {
        {MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
        {MPV_RENDER_PARAM_FLIP_Y, &flipY},
        {MPV_RENDER_PARAM_INVALID, nullptr},
    };
    const int rc = mpv_render_context_render(renderCtx_, renderParams);
    if (rc < 0) {
        return Result<void>::err(translateMpvError(rc, "mpv_render_context_render"));
    }
    return Result<void>::ok();
}

void MpvVideoRenderer::reportSwap() noexcept {
    if (renderCtx_ != nullptr) {
        mpv_render_context_report_swap(renderCtx_);
    }
}

void MpvVideoRenderer::releaseOpenGL() noexcept {
    if (renderCtx_ != nullptr) {
        mpv_render_context_set_update_callback(renderCtx_, nullptr, nullptr);
        mpv_render_context_free(renderCtx_);
        renderCtx_ = nullptr;
        counters_.contextsDestroyed.fetch_add(1, std::memory_order_acq_rel);
    }
    initialized_.store(false, std::memory_order_release);
}

bool MpvVideoRenderer::isInitialized() const noexcept {
    return initialized_.load(std::memory_order_acquire);
}

void MpvVideoRenderer::detachHandle() noexcept {
    handle_ = nullptr;
}

} // namespace aurora::playback::mpv
