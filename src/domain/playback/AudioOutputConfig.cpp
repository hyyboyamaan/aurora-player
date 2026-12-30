#include "aurora/domain/playback/AudioOutputConfig.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace aurora::domain::playback {

namespace {

using errors::ErrorCode;
using errors::makeError;
using errors::Result;

constexpr std::array<std::string_view, 5> kKnownSpdifFormats{
    "ac3", "eac3", "dts", "dts-hd", "truehd",
};

} // namespace

std::string_view toMpvAudioChannels(TargetChannelLayout layout) noexcept {
    switch (layout) {
    case TargetChannelLayout::AutoSafe:
        return "auto-safe";
    case TargetChannelLayout::Stereo:
        return "stereo";
    case TargetChannelLayout::Surround51:
        return "5.1";
    case TargetChannelLayout::Surround71:
        return "7.1";
    }
    return "auto-safe";
}

std::string toMpvAudioSpdif(const std::vector<std::string>& formats) {
    std::string out;
    for (std::size_t i = 0; i < formats.size(); ++i) {
        if (i > 0) {
            out.push_back(',');
        }
        out += formats[i];
    }
    return out;
}

Result<void> validateAudioOutputConfig(const AudioOutputConfig& config) {
    for (const auto& fmt : config.passthroughFormats) {
        if (std::find(kKnownSpdifFormats.begin(), kKnownSpdifFormats.end(), fmt) ==
            kKnownSpdifFormats.end()) {
            return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                               "error.audio.unsupported_passthrough_format",
                                               "Unknown passthrough format: " + fmt, false));
        }
    }
    return Result<void>::ok();
}

std::vector<AudioConflictNotice> evaluatePassthroughConflicts(const AudioOutputConfig& config,
                                                              bool equalizerEnabled,
                                                              bool loudnessEnabled,
                                                              int volumePercent, double speed) {
    std::vector<AudioConflictNotice> notices;
    if (!config.passthroughEnabled) {
        return notices;
    }
    notices.push_back(
        {"software_volume", "Software volume control is bypassed during passthrough."});
    if (equalizerEnabled) {
        notices.push_back({"equalizer", "Equalizer disabled while audio passthrough is active."});
    }
    if (loudnessEnabled) {
        notices.push_back(
            {"loudness", "Loudness normalization disabled while audio passthrough is active."});
    }
    if (volumePercent > 100) {
        notices.push_back({"volume_boost", "Volume boost (>100%) disabled during passthrough."});
    }
    if (std::abs(speed - 1.0) > 1e-3) {
        notices.push_back({"speed", "Playback speed locked to 1.0x during audio passthrough."});
    }
    return notices;
}

PassthroughAttemptResult attemptPassthroughWithFallback(const AudioOutputConfig& config,
                                                        bool deviceSupportsPassthrough) {
    if (!config.passthroughEnabled) {
        return PassthroughAttemptResult{false, false, {}};
    }
    if (!deviceSupportsPassthrough || config.passthroughFormats.empty()) {
        return PassthroughAttemptResult{
            false,
            true,
            "Passthrough unavailable on selected audio device; fell back to decoded PCM.",
        };
    }
    return PassthroughAttemptResult{true, false, {}};
}

} // namespace aurora::domain::playback
