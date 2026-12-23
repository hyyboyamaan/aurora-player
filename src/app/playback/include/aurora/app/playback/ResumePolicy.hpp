#pragma once

#include <chrono>
#include <cstdint>

namespace aurora::app::playback {

enum class ResumeMode : std::uint8_t {
    Ask = 0,
    Always = 1,
    Never = 2,
};

struct ResumeDecision {
    bool eligible{false};
    bool shouldPrompt{false};
    bool shouldAutoSeek{false};
    std::chrono::milliseconds targetPosition{0};
};

/// Evaluates whether a saved playback position is within (>5% and <95%) resume thresholds.
class ResumePolicy {
  public:
    static constexpr int kMinPercentExclusive = 5;
    static constexpr int kMaxPercentExclusive = 95;

    [[nodiscard]] static bool isWithinResumeWindow(std::chrono::milliseconds position,
                                                   std::chrono::milliseconds duration) noexcept;

    [[nodiscard]] static ResumeDecision evaluate(std::chrono::milliseconds position,
                                                 std::chrono::milliseconds duration,
                                                 ResumeMode mode) noexcept;
};

} // namespace aurora::app::playback
