#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace aurora::domain::playback {

enum class SubtitleStylePreset : std::uint8_t {
    Default = 0,
    HighContrast = 1,
    LargeText = 2,
};

struct SubtitleStyle {
    static constexpr int kMinFontSizePx = 16;
    static constexpr int kMaxFontSizePx = 96;
    static constexpr int kMinMarginPx = 0;
    static constexpr int kMaxMarginPx = 500;

    int fontSizePx{44};
    std::string fontFamily{"sans-serif"};
    std::string textColor{"#FFFFFF"};
    std::string outlineColor{"#000000"};
    double outlineSize{2.5};
    double shadowOffset{1.5};
    std::string backgroundColor{"#000000"};
    double backgroundOpacity{0.35};
    int bottomMarginPx{24};
    int verticalPosition{100}; // 0..100
    bool overrideAssStyles{false};

    bool operator==(const SubtitleStyle&) const = default;
};

class SubtitleStyleModel {
  public:
    [[nodiscard]] static SubtitleStyle sanitize(const SubtitleStyle& raw);
    [[nodiscard]] static SubtitleStyle fromPreset(SubtitleStylePreset preset);
    [[nodiscard]] static std::vector<std::pair<std::string, std::string>>
    toMpvProperties(const SubtitleStyle& style, int overlayClearancePx = 0);
};

} // namespace aurora::domain::playback
