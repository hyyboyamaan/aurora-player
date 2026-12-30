#pragma once

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace aurora::app {

struct SeekPreviewChapter final {
    std::int64_t startMs{0};
    std::string title;
};

struct SeekPreviewState final {
    bool visible{false};
    double popupX{0.0};
    std::int64_t timestampMs{0};
    std::string chapterTitle;
    bool thumbnailAllowed{false};
    bool hasThumbnail{false};
};

class SeekPreviewModel final {
  public:
    [[nodiscard]] static double clampPopupX(double pointerX, double popupWidth, double windowWidth,
                                            double marginPx = 8.0) noexcept;

    void setEnabled(bool enabled) noexcept {
        enabled_ = enabled;
    }
    void setAllowNetworkThumbnails(bool allow) noexcept {
        allowNetwork_ = allow;
    }
    void setChapters(std::vector<SeekPreviewChapter> chapters);

    [[nodiscard]] SeekPreviewState evaluateHover(double pointerX, double popupWidth,
                                                 double windowWidth, std::int64_t timestampMs,
                                                 bool isNetworkStream, bool thumbnailReady) const;

  private:
    bool enabled_{true};
    bool allowNetwork_{false};
    std::vector<SeekPreviewChapter> chapters_;
};

} // namespace aurora::app
