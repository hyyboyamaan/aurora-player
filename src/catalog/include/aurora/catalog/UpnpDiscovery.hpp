#pragma once

#include "aurora/domain/errors/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace aurora::catalog {

struct UpnpDeviceInfo {
    std::string usn;
    std::string friendlyName;
    std::string locationUrl;
    std::string sourceIp;
};

struct UpnpMediaItem {
    std::string id;
    std::string title;
    std::string streamUrl;
    bool isContainer{false};
};

class UpnpDiscoveryManager {
  public:
    static constexpr std::size_t kMaxXmlBytes = 512u * 1024u;
    static constexpr int kMaxXmlDepth = 16;

    void setDiscoveryEnabled(bool enabled) noexcept;
    [[nodiscard]] bool discoveryEnabled() const noexcept {
        return discoveryEnabled_;
    }
    [[nodiscard]] bool isSocketOpen() const noexcept {
        return socketOpen_;
    }

    [[nodiscard]] domain::errors::Result<void> beginLocalSearch(std::string_view interfaceName,
                                                                std::string_view subnetDescription);

    [[nodiscard]] static bool isPrivateLanIpv4(std::string_view ip) noexcept;

    [[nodiscard]] domain::errors::Result<UpnpDeviceInfo>
    parseSsdpAndDeviceXml(std::string_view sourceIp, std::string_view locationUrl,
                          std::string_view deviceXml) const;

    [[nodiscard]] domain::errors::Result<std::vector<UpnpMediaItem>>
    parseDidlLiteXml(std::string_view didlXml) const;

    [[nodiscard]] static std::string_view platformPermissionNote() noexcept;

  private:
    bool discoveryEnabled_{false};
    bool socketOpen_{false};
    std::string activeInterface_;
    std::string activeSubnet_;
};

} // namespace aurora::catalog
