#pragma once

#include <cstdint>
#include <string>

namespace aurora::app {

enum class DesktopWindowMode {
    Normal,
    Borderless,
    MiniPlayer,
};

struct WindowGeometryRect final {
    int x{100};
    int y{100};
    int width{1280};
    int height{720};

    [[nodiscard]] bool isValid() const noexcept {
        return width >= 240 && height >= 135;
    }
    [[nodiscard]] bool operator==(const WindowGeometryRect&) const = default;
};

struct RenderContextCounters final {
    std::uint32_t allocations{1};
    std::uint32_t releases{0};
    std::int64_t preservedPositionMs{0};

    [[nodiscard]] bool hasLeak() const noexcept {
        return allocations != releases + 1U;
    }
};

class WindowModeModel final {
  public:
    WindowModeModel();

    [[nodiscard]] DesktopWindowMode mode() const noexcept {
        return mode_;
    }
    [[nodiscard]] bool alwaysOnTop() const noexcept {
        return alwaysOnTop_;
    }
    [[nodiscard]] WindowGeometryRect activeGeometry() const noexcept;

    void setMode(DesktopWindowMode mode, std::int64_t currentPlaybackPosMs = 0);
    void setAlwaysOnTop(bool onTop, std::int64_t currentPlaybackPosMs = 0);
    bool updateGeometryForMode(DesktopWindowMode mode, const WindowGeometryRect& rect);

    [[nodiscard]] const RenderContextCounters& renderCounters() const noexcept {
        return counters_;
    }

    [[nodiscard]] static std::string platformAlwaysOnTopNote(std::string_view platform);

  private:
    DesktopWindowMode mode_{DesktopWindowMode::Normal};
    bool alwaysOnTop_{false};
    WindowGeometryRect normalRect_{100, 100, 1280, 720};
    WindowGeometryRect borderlessRect_{0, 0, 1280, 720};
    WindowGeometryRect miniPlayerRect_{40, 40, 360, 202};
    RenderContextCounters counters_;
};

} // namespace aurora::app
