#include "aurora/app/SeekPreviewModel.hpp"

#include <utility>

namespace aurora::app {

double SeekPreviewModel::clampPopupX(double pointerX, double popupWidth, double windowWidth,
                                     double marginPx) noexcept {
    const double minX = marginPx;
    const double maxX = std::max(minX, windowWidth - popupWidth - marginPx);
    const double desired = pointerX - (popupWidth * 0.5);
    return std::clamp(desired, minX, maxX);
}

void SeekPreviewModel::setChapters(std::vector<SeekPreviewChapter> chapters) {
    chapters_ = std::move(chapters);
}

SeekPreviewState SeekPreviewModel::evaluateHover(double pointerX, double popupWidth,
                                                 double windowWidth, std::int64_t timestampMs,
                                                 bool isNetworkStream, bool thumbnailReady) const {
    SeekPreviewState st;
    st.visible = true;
    st.popupX = clampPopupX(pointerX, popupWidth, windowWidth);
    st.timestampMs = std::max<std::int64_t>(0, timestampMs);
    st.thumbnailAllowed = enabled_ && (!isNetworkStream || allowNetwork_);
    st.hasThumbnail = st.thumbnailAllowed && thumbnailReady;

    for (const auto& ch : chapters_) {
        if (ch.startMs <= st.timestampMs) {
            st.chapterTitle = ch.title;
        }
    }
    return st;
}

} // namespace aurora::app
