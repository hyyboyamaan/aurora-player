#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace aurora::domain::playback {

enum class ReplayGainMode : std::uint8_t {
    Off = 0,
    Track = 1,
    Album = 2,
};

struct ReplayGainTags {
    std::optional<double> trackGainDb{};
    std::optional<double> trackPeak{};
    std::optional<double> albumGainDb{};
    std::optional<double> albumPeak{};
};

struct ReplayGainConfig {
    ReplayGainMode mode{ReplayGainMode::Off};
    double preampDb{0.0};
    double fallbackGainDb{0.0};
    bool clipPrevention{true};
    bool loudnessNormalization{false};
};

struct ReplayGainEvaluation {
    double appliedGainDb{0.0};
    bool clipGuarded{false};
    bool usedFallback{false};
};

class ReplayGainModel {
  public:
    static constexpr double kMinPreampDb = -15.0;
    static constexpr double kMaxPreampDb = 15.0;

    [[nodiscard]] static std::string_view mpvReplayGainOption(ReplayGainMode mode) noexcept;

    [[nodiscard]] static ReplayGainEvaluation evaluate(const ReplayGainTags& tags,
                                                       const ReplayGainConfig& config) noexcept;

    [[nodiscard]] static std::string buildLoudnormFilter(bool enabled);
    [[nodiscard]] static std::string formatDiagnosticsLine(const ReplayGainEvaluation& eval,
                                                           const ReplayGainConfig& config);
};

} // namespace aurora::domain::playback
