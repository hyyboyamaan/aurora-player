#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::domain::playback {

enum class EqualizerPreset : std::uint8_t {
    Flat = 0,
    BassBoost = 1,
    Vocal = 2,
    Treble = 3,
    Night = 4,
};

struct EqualizerState {
    static constexpr std::array<int, 10> kBandFrequenciesHz{
        31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000,
    };
    static constexpr double kMinGainDb = -12.0;
    static constexpr double kMaxGainDb = 12.0;

    bool enabled{false};
    std::array<double, 10> bandsDb{};
    double preampDb{0.0};
    double balance{0.0}; // -1.0 (left) .. +1.0 (right)
    bool nightModeDrc{false};
    bool limiterEnabled{true};
    std::string presetName{"Flat"};

    bool operator==(const EqualizerState&) const = default;
};

class EqualizerModel {
  public:
    [[nodiscard]] static EqualizerState sanitize(const EqualizerState& raw) noexcept;
    [[nodiscard]] static EqualizerState fromPreset(EqualizerPreset preset);
    [[nodiscard]] static double peakBoostDb(const EqualizerState& state) noexcept;
    [[nodiscard]] static bool isClippingRisk(const EqualizerState& state,
                                             double volume01 = 1.0) noexcept;
    [[nodiscard]] static bool isSoftBoostAllowed(const EqualizerState& state,
                                                 double volume01) noexcept;

    /// Builds a typed FFmpeg/libmpv `af` filter chain string with zero untrusted string input.
    [[nodiscard]] static std::string buildMpvAfFilterChain(const EqualizerState& state);

    [[nodiscard]] static std::string serializeJson(const EqualizerState& state);
    [[nodiscard]] static EqualizerState deserializeJson(std::string_view json);
};

} // namespace aurora::domain::playback
