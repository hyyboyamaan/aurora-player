#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::domain::playback {

struct StreamVariantInfo {
    std::int64_t bandwidthBps{0};
    std::string resolution;
    std::string uri;
};

struct StreamLiveState {
    bool isLive{false};
    bool behindLiveEdge{false};
    std::optional<std::string> activeVariantLabel;
};

class StreamingProtocolPolicy {
  public:
    void setRtspEnabled(bool enabled) noexcept {
        rtspEnabled_ = enabled;
    }
    [[nodiscard]] bool rtspEnabled() const noexcept {
        return rtspEnabled_;
    }

    [[nodiscard]] std::string mpvProtocolWhitelist() const;
    [[nodiscard]] bool isSchemeAllowed(std::string_view scheme) const noexcept;

    [[nodiscard]] static bool isLiveHlsPlaylist(std::string_view m3u8Content) noexcept;
    [[nodiscard]] static std::vector<StreamVariantInfo>
    parseHlsMasterVariants(std::string_view m3u8Content);

  private:
    bool rtspEnabled_{false};
};

} // namespace aurora::domain::playback
