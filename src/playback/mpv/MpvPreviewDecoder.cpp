#include "aurora/playback/mpv/MpvPreviewDecoder.hpp"

#include <algorithm>
#include <cstring>
#include <memory>
#include <mpv/client.h>
#include <string>

namespace aurora::playback::mpv {

namespace {

struct MpvHandleDeleter {
    void operator()(mpv_handle* h) const noexcept {
        if (h != nullptr) {
            mpv_destroy(h);
        }
    }
};

using ScopedMpvHandle = std::unique_ptr<mpv_handle, MpvHandleDeleter>;

} // namespace

aurora::domain::errors::Result<aurora::catalog::PreviewThumbFrame>
MpvPreviewDecoder::decodeFrame(const aurora::catalog::PreviewThumbRequest& req,
                               std::int64_t bucketMs) {
    using aurora::catalog::PreviewThumbFrame;
    using aurora::domain::errors::ErrorCode;
    using aurora::domain::errors::makeError;

    if (req.mediaId.empty() || req.isNetworkStream) {
        return aurora::domain::errors::Result<PreviewThumbFrame>::err(
            makeError(ErrorCode::PlaybackOpenFailed, "error.preview.unsupported",
                      "preview decode disabled for empty or network source"));
    }

    std::lock_guard<std::mutex> lock(mutex_);
    ScopedMpvHandle handle(mpv_create());
    if (!handle) {
        return aurora::domain::errors::Result<PreviewThumbFrame>::err(
            makeError(ErrorCode::PlaybackInitFailed, "error.preview.init_failed",
                      "mpv_create failed for preview decoder"));
    }

    (void)mpv_set_option_string(handle.get(), "config", "no");
    (void)mpv_set_option_string(handle.get(), "load-scripts", "no");
    (void)mpv_set_option_string(handle.get(), "terminal", "no");
    (void)mpv_set_option_string(handle.get(), "vo", "null");
    (void)mpv_set_option_string(handle.get(), "ao", "null");
    (void)mpv_set_option_string(handle.get(), "aid", "no");
    (void)mpv_set_option_string(handle.get(), "sid", "no");
    (void)mpv_set_option_string(handle.get(), "pause", "yes");
    (void)mpv_set_option_string(handle.get(), "hr-seek", "no");

    if (mpv_initialize(handle.get()) < 0) {
        return aurora::domain::errors::Result<PreviewThumbFrame>::err(
            makeError(ErrorCode::PlaybackInitFailed, "error.preview.init_failed",
                      "mpv_initialize failed for preview decoder"));
    }

    const char* loadCmd[] = {"loadfile", req.mediaId.c_str(), "replace", nullptr};
    if (mpv_command(handle.get(), loadCmd) < 0) {
        return aurora::domain::errors::Result<PreviewThumbFrame>::err(makeError(
            ErrorCode::PlaybackOpenFailed, "error.preview.open_failed", "preview loadfile failed"));
    }

    bool loaded = false;
    for (int i = 0; i < 60; ++i) {
        const mpv_event* ev = mpv_wait_event(handle.get(), 0.05);
        if (ev == nullptr || ev->event_id == MPV_EVENT_NONE) {
            continue;
        }
        if (ev->event_id == MPV_EVENT_FILE_LOADED) {
            loaded = true;
            break;
        }
        if (ev->event_id == MPV_EVENT_END_FILE) {
            break;
        }
    }
    if (!loaded) {
        return aurora::domain::errors::Result<PreviewThumbFrame>::err(
            makeError(ErrorCode::PlaybackOpenFailed, "error.preview.load_timeout",
                      "preview decoder failed to load file"));
    }

    const std::string seekSec =
        std::to_string(static_cast<double>(std::max<std::int64_t>(0, bucketMs)) / 1000.0);
    const char* seekCmd[] = {"seek", seekSec.c_str(), "absolute+keyframes", nullptr};
    (void)mpv_command(handle.get(), seekCmd);
    for (int i = 0; i < 20; ++i) {
        const mpv_event* ev = mpv_wait_event(handle.get(), 0.02);
        if (ev != nullptr && ev->event_id == MPV_EVENT_PLAYBACK_RESTART) {
            break;
        }
    }

    mpv_node result{};
    const char* shotCmd[] = {"screenshot-raw", "video", nullptr};
    const int shotRc = mpv_command_ret(handle.get(), shotCmd, &result);
    if (shotRc < 0 || result.format != MPV_FORMAT_NODE_MAP || result.u.list == nullptr) {
        mpv_free_node_contents(&result);
        return aurora::domain::errors::Result<PreviewThumbFrame>::err(
            makeError(ErrorCode::PlaybackDecoderError, "error.preview.decode_failed",
                      "screenshot-raw returned no frame"));
    }

    int srcW = 0;
    int srcH = 0;
    int stride = 0;
    const std::uint8_t* raw = nullptr;
    std::size_t rawSize = 0;
    const mpv_node_list* map = result.u.list;
    for (int i = 0; i < map->num; ++i) {
        const char* k = map->keys[i];
        const mpv_node& v = map->values[i];
        if (std::strcmp(k, "w") == 0 && v.format == MPV_FORMAT_INT64) {
            srcW = static_cast<int>(v.u.int64);
        } else if (std::strcmp(k, "h") == 0 && v.format == MPV_FORMAT_INT64) {
            srcH = static_cast<int>(v.u.int64);
        } else if (std::strcmp(k, "stride") == 0 && v.format == MPV_FORMAT_INT64) {
            stride = static_cast<int>(v.u.int64);
        } else if (std::strcmp(k, "data") == 0 && v.format == MPV_FORMAT_BYTE_ARRAY &&
                   v.u.ba != nullptr) {
            raw = static_cast<const std::uint8_t*>(v.u.ba->data);
            rawSize = v.u.ba->size;
        }
    }

    if (srcW <= 0 || srcH <= 0 || stride < srcW * 4 || raw == nullptr ||
        rawSize < static_cast<std::size_t>(stride) * static_cast<std::size_t>(srcH)) {
        mpv_free_node_contents(&result);
        return aurora::domain::errors::Result<PreviewThumbFrame>::err(
            makeError(ErrorCode::PlaybackDecoderError, "error.preview.invalid_frame",
                      "screenshot-raw returned invalid dimensions"));
    }

    const int outW = std::max(1, std::min(req.width, srcW));
    const int outH = std::max(1, std::min(req.height, srcH));
    PreviewThumbFrame frame;
    frame.bucketMs = bucketMs;
    frame.width = outW;
    frame.height = outH;
    frame.rgbaBytes.resize(static_cast<std::size_t>(outW) * static_cast<std::size_t>(outH) * 4U);

    for (int y = 0; y < outH; ++y) {
        const int sy = (y * srcH) / outH;
        const std::uint8_t* srcRow =
            raw + static_cast<std::size_t>(sy) * static_cast<std::size_t>(stride);
        std::uint8_t* dstRow = frame.rgbaBytes.data() +
                               static_cast<std::size_t>(y) * static_cast<std::size_t>(outW) * 4U;
        for (int x = 0; x < outW; ++x) {
            const int sx = (x * srcW) / outW;
            const std::uint8_t b = srcRow[sx * 4 + 0];
            const std::uint8_t g = srcRow[sx * 4 + 1];
            const std::uint8_t r = srcRow[sx * 4 + 2];
            dstRow[x * 4 + 0] = r;
            dstRow[x * 4 + 1] = g;
            dstRow[x * 4 + 2] = b;
            dstRow[x * 4 + 3] = 255;
        }
    }

    mpv_free_node_contents(&result);
    return aurora::domain::errors::Result<PreviewThumbFrame>::ok(std::move(frame));
}

} // namespace aurora::playback::mpv
