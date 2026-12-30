#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace aurora::domain::playback {

enum class HdrToneMapMode : std::uint8_t {
    Auto = 0,
    ForceSdrToneMap = 1,
};

enum class ColorRange : std::uint8_t {
    Unknown = 0,
    Limited = 1,
    Full = 2,
};

struct SourceColorInfo {
    std::string primaries;
    std::string gamma;
    ColorRange range{ColorRange::Unknown};

    [[nodiscard]] bool isHdr() const noexcept;
};

class ColorPipeline {
  public:
    [[nodiscard]] static ColorRange parseColorRange(std::string_view value) noexcept;
    [[nodiscard]] static std::vector<std::pair<std::string, std::string>>
    mpvColorOptions(const SourceColorInfo& source, HdrToneMapMode mode,
                    bool displayHdrCapable) noexcept;
};

} // namespace aurora::domain::playback
