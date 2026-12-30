#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>

namespace aurora::domain::playback {

enum class HwdecFailureKind : std::uint8_t {
    InitFailed = 0,
    MidStreamDecodeError = 1,
    CorruptOutputHeuristic = 2,
};

struct HwdecFallbackDecision {
    bool shouldFallback{false};
    std::chrono::milliseconds resumePosition{0};
    std::string noticeText;
};

/// Coordinates deterministic one-shot hardware-to-software decode fallback per item,
/// remembering failing (codec, hwdecApi) pairs for the session to prevent flip-flopping.
class HwdecFallbackPolicy {
  public:
    static constexpr std::string_view kFallbackNotice = "Using software decoding";

    void setForceSoftwareOnly(bool force) noexcept {
        forceSoftwareOnly_ = force;
    }
    [[nodiscard]] bool forceSoftwareOnly() const noexcept {
        return forceSoftwareOnly_;
    }

    void beginItem(std::string_view itemId) noexcept;

    [[nodiscard]] bool shouldUseHardwareFor(std::string_view videoCodec,
                                            std::string_view hwdecApi) const;

    [[nodiscard]] HwdecFallbackDecision onHwdecFailure(HwdecFailureKind kind,
                                                       std::string_view videoCodec,
                                                       std::string_view hwdecApi,
                                                       std::chrono::milliseconds currentPosition);

    [[nodiscard]] bool hasFallenBackOnCurrentItem() const noexcept {
        return fallenBackCurrentItem_;
    }

  private:
    bool forceSoftwareOnly_{false};
    bool fallenBackCurrentItem_{false};
    std::string currentItemId_;
    std::set<std::string, std::less<>> failedCombos_;
};

} // namespace aurora::domain::playback
