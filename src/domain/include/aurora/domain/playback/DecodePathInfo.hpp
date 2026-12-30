#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::domain::playback {

enum class HwdecPolicy : std::uint8_t {
    AutoSafe = 0,
    PreferHardware = 1,
    SoftwareOnly = 2,
};

struct DecodePathInfo {
    bool isHardware{false};
    std::string activeApi{"none"};
    std::string videoCodec;
    std::int32_t width{0};
    std::int32_t height{0};
    std::string fallbackReason;
    std::vector<std::string> compiledApis;

    bool operator==(const DecodePathInfo&) const = default;
};

class HwdecDiagnostics {
  public:
    [[nodiscard]] static std::string_view mpvHwdecOption(HwdecPolicy policy) noexcept;

    [[nodiscard]] static DecodePathInfo fromEngineProbe(std::string_view hwdecCurrent,
                                                        std::string_view videoCodec,
                                                        std::int32_t width, std::int32_t height,
                                                        std::vector<std::string> compiledApis = {},
                                                        std::string_view fallbackReason = {});

    [[nodiscard]] static std::string formatRedactedSummary(const DecodePathInfo& info);
};

} // namespace aurora::domain::playback
