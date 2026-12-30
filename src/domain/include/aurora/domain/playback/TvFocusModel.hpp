#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>

namespace aurora::domain::playback {

enum class DpadDirection : std::uint8_t {
    Up = 0,
    Down = 1,
    Left = 2,
    Right = 3,
};

struct OverscanMargins {
    int horizontalPx{0};
    int verticalPx{0};
};

struct TvLayoutProfile {
    bool largeScreenMode{false};
    double scaleFactor{1.0};
    int rowHeightPx{48};
    int focusRingWidthPx{2};

    [[nodiscard]] static TvLayoutProfile create(bool enabled, bool isAndroidTvLeanback,
                                                int viewportWidthPx) noexcept;
    [[nodiscard]] static OverscanMargins overscanSafeMargins(int viewportWidthPx,
                                                             int viewportHeightPx) noexcept;
};

/// Predictable D-pad focus navigator with per-screen focus memory and zero focus traps.
class TvFocusNavigator {
  public:
    void registerScreen(std::string_view screenId, std::size_t itemCount, std::size_t columns = 1);
    void enterScreen(std::string_view screenId);
    [[nodiscard]] std::string_view activeScreen() const noexcept {
        return activeScreen_;
    }
    [[nodiscard]] std::size_t focusedIndex() const noexcept;

    /// Moves focus along D-pad direction. Returns false only if screen has 0 items,
    /// or signals back-rail transition when Left is pressed at column 0.
    bool moveFocus(DpadDirection dir);
    [[nodiscard]] bool backRailRequested() const noexcept {
        return backRailRequested_;
    }

  private:
    struct ScreenState {
        std::size_t itemCount{0};
        std::size_t columns{1};
        std::size_t focusedIndex{0};
    };

    std::string activeScreen_;
    bool backRailRequested_{false};
    std::map<std::string, ScreenState, std::less<>> screens_;
};

} // namespace aurora::domain::playback
