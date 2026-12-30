#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace aurora::domain::playback {

enum class TargetChannelLayout {
    AutoSafe,
    Stereo,
    Surround51,
    Surround71,
};

struct AudioOutputConfig final {
    TargetChannelLayout layout{TargetChannelLayout::AutoSafe};
    bool normalizeDownmix{false};
    bool passthroughEnabled{false};
    std::vector<std::string> passthroughFormats;
};

struct AudioConflictNotice final {
    std::string feature;
    std::string notice;
};

struct PassthroughAttemptResult final {
    bool activePassthrough{false};
    bool fellBackToPcm{false};
    std::string notice;
};

[[nodiscard]] std::string_view toMpvAudioChannels(TargetChannelLayout layout) noexcept;
[[nodiscard]] std::string toMpvAudioSpdif(const std::vector<std::string>& formats);

[[nodiscard]] errors::Result<void> validateAudioOutputConfig(const AudioOutputConfig& config);

[[nodiscard]] std::vector<AudioConflictNotice>
evaluatePassthroughConflicts(const AudioOutputConfig& config, bool equalizerEnabled,
                             bool loudnessEnabled, int volumePercent, double speed);

[[nodiscard]] PassthroughAttemptResult
attemptPassthroughWithFallback(const AudioOutputConfig& config, bool deviceSupportsPassthrough);

} // namespace aurora::domain::playback
