#pragma once

#include <string>
#include <string_view>

namespace aurora::platform {

class LinuxPortalPathPolicy {
  public:
    [[nodiscard]] static bool isDocumentPortalPath(std::string_view path) noexcept;
    [[nodiscard]] static bool canAutoDiscoverSidecars(std::string_view path) noexcept;
    [[nodiscard]] static std::string portalLimitationMessage();
};

class LinuxPortalInhibitor {
  public:
    ~LinuxPortalInhibitor();

    void setPlayingVideo(bool playingVideo) noexcept;
    [[nodiscard]] bool isInhibited() const noexcept {
        return active_;
    }

  private:
    bool active_{false};
};

} // namespace aurora::platform
