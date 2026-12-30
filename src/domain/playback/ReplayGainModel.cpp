#include "aurora/domain/playback/ReplayGainModel.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace aurora::domain::playback {

std::string_view ReplayGainModel::mpvReplayGainOption(ReplayGainMode mode) noexcept {
    switch (mode) {
    case ReplayGainMode::Off:
        return "no";
    case ReplayGainMode::Track:
        return "track";
    case ReplayGainMode::Album:
        return "album";
    }
    return "no";
}

ReplayGainEvaluation ReplayGainModel::evaluate(const ReplayGainTags& tags,
                                               const ReplayGainConfig& config) noexcept {
    ReplayGainEvaluation eval;
    if (config.mode == ReplayGainMode::Off) {
        return eval;
    }

    const double preamp = std::isfinite(config.preampDb)
                              ? std::clamp(config.preampDb, kMinPreampDb, kMaxPreampDb)
                              : 0.0;
    std::optional<double> rawGain;
    std::optional<double> peak;

    if (config.mode == ReplayGainMode::Album) {
        rawGain = tags.albumGainDb.has_value() ? tags.albumGainDb : tags.trackGainDb;
        peak = tags.albumPeak.has_value() ? tags.albumPeak : tags.trackPeak;
    } else {
        rawGain = tags.trackGainDb;
        peak = tags.trackPeak;
    }

    double gain = 0.0;
    if (rawGain.has_value() && std::isfinite(*rawGain)) {
        gain = *rawGain;
    } else {
        eval.usedFallback = true;
        gain = std::isfinite(config.fallbackGainDb) ? config.fallbackGainDb : 0.0;
    }
    gain += preamp;

    if (config.clipPrevention && peak.has_value() && std::isfinite(*peak) && *peak > 0.0) {
        const double maxSafeGainDb = 20.0 * std::log10(1.0 / *peak);
        if (gain > maxSafeGainDb) {
            gain = maxSafeGainDb;
            eval.clipGuarded = true;
        }
    }

    eval.appliedGainDb = gain;
    return eval;
}

std::string ReplayGainModel::buildLoudnormFilter(bool enabled) {
    if (!enabled) {
        return {};
    }
    return "lavfi=[dynaudnorm=f=150:g=15]";
}

std::string ReplayGainModel::formatDiagnosticsLine(const ReplayGainEvaluation& eval,
                                                   const ReplayGainConfig& config) {
    if (config.mode == ReplayGainMode::Off && !config.loudnessNormalization) {
        return "ReplayGain: Off";
    }
    char buf[128];
    std::snprintf(buf, sizeof(buf), "ReplayGain: %.2f dB (%s%s%s)", eval.appliedGainDb,
                  std::string(mpvReplayGainOption(config.mode)).c_str(),
                  eval.clipGuarded ? ", clip-guarded" : "",
                  config.loudnessNormalization ? ", loudnorm" : "");
    return std::string(buf);
}

} // namespace aurora::domain::playback
