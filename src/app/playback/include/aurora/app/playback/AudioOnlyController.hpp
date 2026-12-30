#pragma once

#include <cstdint>
#include <string_view>

namespace aurora::app::playback {

struct AudioOnlyState final {
    bool audioOnly{false};
    bool renderSurfaceActive{true};
    std::string_view mpvVidProperty{"auto"};
    std::int64_t preservedPositionMs{0};
    std::uint64_t framesDrawnWhileAudioOnly{0};
};

class AudioOnlyController final {
  public:
    void onMediaLoaded(bool isAudioOnlyFile);
    void setUserAudioOnly(bool enabled, std::int64_t currentPosMs);
    void onBackgroundChanged(bool inBackground, bool isAndroid, std::int64_t currentPosMs);
    void recordFrameDrawn() noexcept;

    [[nodiscard]] const AudioOnlyState& state() const noexcept {
        return state_;
    }

  private:
    AudioOnlyState state_;
    bool userOverride_{false};
};

} // namespace aurora::app::playback
