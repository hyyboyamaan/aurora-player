#include "aurora/domain/playback/TvFocusModel.hpp"

#include <algorithm>
#include <cmath>

namespace aurora::domain::playback {

TvLayoutProfile TvLayoutProfile::create(bool enabled, bool isAndroidTvLeanback,
                                        int viewportWidthPx) noexcept {
    TvLayoutProfile p;
    const bool suggestLarge = isAndroidTvLeanback || viewportWidthPx >= 1920;
    p.largeScreenMode = enabled || suggestLarge;
    if (p.largeScreenMode) {
        p.scaleFactor = (viewportWidthPx >= 3840) ? 2.0 : 1.5;
        p.rowHeightPx = static_cast<int>(std::lround(48.0 * p.scaleFactor));
        p.focusRingWidthPx = 3;
    }
    return p;
}

OverscanMargins TvLayoutProfile::overscanSafeMargins(int viewportWidthPx,
                                                     int viewportHeightPx) noexcept {
    const int w = std::max(0, viewportWidthPx);
    const int h = std::max(0, viewportHeightPx);
    return OverscanMargins{
        static_cast<int>(std::lround(static_cast<double>(w) * 0.05)),
        static_cast<int>(std::lround(static_cast<double>(h) * 0.05)),
    };
}

void TvFocusNavigator::registerScreen(std::string_view screenId, std::size_t itemCount,
                                      std::size_t columns) {
    const std::size_t cols = std::max<std::size_t>(1, columns);
    auto& st = screens_[std::string(screenId)];
    st.itemCount = itemCount;
    st.columns = cols;
    if (itemCount == 0) {
        st.focusedIndex = 0;
    } else if (st.focusedIndex >= itemCount) {
        st.focusedIndex = itemCount - 1;
    }
}

void TvFocusNavigator::enterScreen(std::string_view screenId) {
    activeScreen_ = std::string(screenId);
    backRailRequested_ = false;
}

std::size_t TvFocusNavigator::focusedIndex() const noexcept {
    const auto it = screens_.find(activeScreen_);
    if (it == screens_.end()) {
        return 0;
    }
    return it->second.focusedIndex;
}

bool TvFocusNavigator::moveFocus(DpadDirection dir) {
    backRailRequested_ = false;
    auto it = screens_.find(activeScreen_);
    if (it == screens_.end() || it->second.itemCount == 0) {
        return false;
    }
    auto& st = it->second;
    const std::size_t idx = st.focusedIndex;
    const std::size_t cols = st.columns;
    const std::size_t count = st.itemCount;

    switch (dir) {
    case DpadDirection::Right:
        if (idx + 1 < count) {
            st.focusedIndex = idx + 1;
        }
        return true;
    case DpadDirection::Left:
        if ((idx % cols) == 0) {
            backRailRequested_ = true; // Never trap focus at left edge.
        } else {
            st.focusedIndex = idx - 1;
        }
        return true;
    case DpadDirection::Down:
        if (idx + cols < count) {
            st.focusedIndex = idx + cols;
        }
        return true;
    case DpadDirection::Up:
        if (idx >= cols) {
            st.focusedIndex = idx - cols;
        }
        return true;
    }
    return true;
}

} // namespace aurora::domain::playback
