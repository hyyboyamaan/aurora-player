#include "aurora/app/playback/ResumePolicy.hpp"

namespace aurora::app::playback {

bool ResumePolicy::isWithinResumeWindow(std::chrono::milliseconds position,
                                        std::chrono::milliseconds duration) noexcept {
    const std::int64_t posMs = position.count();
    const std::int64_t durMs = duration.count();
    if (durMs <= 0 || posMs <= 0 || posMs >= durMs) {
        return false;
    }
    // Strictly > 5% and < 95% without floating-point rounding drift.
    return (posMs * 100 > durMs * kMinPercentExclusive) &&
           (posMs * 100 < durMs * kMaxPercentExclusive);
}

ResumeDecision ResumePolicy::evaluate(std::chrono::milliseconds position,
                                      std::chrono::milliseconds duration,
                                      ResumeMode mode) noexcept {
    if (mode == ResumeMode::Never || !isWithinResumeWindow(position, duration)) {
        return ResumeDecision{};
    }
    return ResumeDecision{
        .eligible = true,
        .shouldPrompt = (mode == ResumeMode::Ask),
        .shouldAutoSeek = (mode == ResumeMode::Always),
        .targetPosition = position,
    };
}

} // namespace aurora::app::playback
