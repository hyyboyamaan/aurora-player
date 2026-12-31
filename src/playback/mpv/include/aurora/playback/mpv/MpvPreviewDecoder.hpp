#pragma once

#include "aurora/catalog/PreviewThumbnailProvider.hpp"

#include <mutex>

namespace aurora::playback::mpv {

/// Isolated offscreen libmpv preview-frame decoder (never shares the live playback handle).
class MpvPreviewDecoder final : public aurora::catalog::IPreviewFrameDecoder {
  public:
    MpvPreviewDecoder() = default;
    ~MpvPreviewDecoder() override = default;

    [[nodiscard]] aurora::domain::errors::Result<aurora::catalog::PreviewThumbFrame>
    decodeFrame(const aurora::catalog::PreviewThumbRequest& req, std::int64_t bucketMs) override;

  private:
    std::mutex mutex_{};
};

} // namespace aurora::playback::mpv
