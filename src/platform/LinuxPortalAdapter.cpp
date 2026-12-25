#include "aurora/platform/LinuxPortalAdapter.hpp"

namespace aurora::platform {

bool LinuxPortalPathPolicy::isDocumentPortalPath(std::string_view path) noexcept {
    if (!path.starts_with("/run/user/")) {
        return false;
    }
    return path.find("/doc/") != std::string_view::npos;
}

bool LinuxPortalPathPolicy::canAutoDiscoverSidecars(std::string_view path) noexcept {
    return !isDocumentPortalPath(path);
}

std::string LinuxPortalPathPolicy::portalLimitationMessage() {
    return "Sandboxed file access only grants permission to the selected file; nearby subtitle "
           "files cannot be auto-detected unless opened explicitly.";
}

LinuxPortalInhibitor::~LinuxPortalInhibitor() {
    setPlayingVideo(false);
}

void LinuxPortalInhibitor::setPlayingVideo(bool playingVideo) noexcept {
    active_ = playingVideo;
}

} // namespace aurora::platform
