#pragma once

#include <cstdint>
#include <string_view>

namespace aurora::domain::playback {

enum class VideoAdjustControl : std::uint8_t {
    Brightness = 0,
    Contrast = 1,
    Saturation = 2,
    Hue = 3,
    Gamma = 4,
};

struct VideoAdjustCapabilities {
    bool brightness{false};
    bool contrast{false};
    bool saturation{false};
    bool hue{false};
    bool gamma{false};

    [[nodiscard]] bool supports(VideoAdjustControl ctrl) const noexcept;
    [[nodiscard]] bool anySupported() const noexcept;
};

struct VideoAdjustValues {
    static constexpr int kMinValue = -100;
    static constexpr int kMaxValue = 100;

    int brightness{0};
    int contrast{0};
    int saturation{0};
    int hue{0};
    int gamma{0};

    bool operator==(const VideoAdjustValues&) const = default;
};

class VideoAdjustModel {
  public:
    [[nodiscard]] static VideoAdjustValues sanitize(const VideoAdjustValues& raw) noexcept;
    [[nodiscard]] static std::string_view mpvPropertyName(VideoAdjustControl ctrl) noexcept;
    [[nodiscard]] static std::string_view explanationNote() noexcept;

    [[nodiscard]] const VideoAdjustValues& values() const noexcept {
        return values_;
    }
    [[nodiscard]] const VideoAdjustCapabilities& capabilities() const noexcept {
        return caps_;
    }

    void setCapabilities(const VideoAdjustCapabilities& caps) noexcept {
        caps_ = caps;
    }

    bool setControl(VideoAdjustControl ctrl, int value) noexcept;
    void resetControl(VideoAdjustControl ctrl) noexcept;
    void resetAll() noexcept;

  private:
    VideoAdjustCapabilities caps_{};
    VideoAdjustValues values_{};
};

} // namespace aurora::domain::playback
