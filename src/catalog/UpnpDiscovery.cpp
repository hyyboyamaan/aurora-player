#include "aurora/catalog/UpnpDiscovery.hpp"

#include "aurora/domain/errors/Error.hpp"
#include "aurora/domain/playback/NetworkStream.hpp"

#include <charconv>

namespace aurora::catalog {

using namespace aurora::domain::errors;

namespace {

bool containsDtdOrEntity(std::string_view xml) noexcept {
    return xml.find("<!DOCTYPE") != std::string_view::npos ||
           xml.find("<!ENTITY") != std::string_view::npos ||
           xml.find("<!doctype") != std::string_view::npos ||
           xml.find("<!entity") != std::string_view::npos;
}

bool exceedsMaxXmlDepth(std::string_view xml, int maxDepth) noexcept {
    int depth = 0;
    std::size_t pos = 0;
    while (pos < xml.size()) {
        const auto lt = xml.find('<', pos);
        if (lt == std::string_view::npos) {
            break;
        }
        const auto gt = xml.find('>', lt + 1);
        if (gt == std::string_view::npos) {
            return true;
        }
        const std::string_view tag = xml.substr(lt + 1, gt - lt - 1);
        if (!tag.empty() && tag.front() != '?' && tag.front() != '!') {
            if (tag.front() == '/') {
                --depth;
                if (depth < 0) {
                    return true;
                }
            } else if (tag.back() != '/') {
                ++depth;
                if (depth > maxDepth) {
                    return true;
                }
            }
        }
        pos = gt + 1;
    }
    return false;
}

std::string extractTagValue(std::string_view xml, std::string_view openTag,
                            std::string_view closeTag) {
    const auto start = xml.find(openTag);
    if (start == std::string_view::npos) {
        return {};
    }
    const auto valStart = start + openTag.size();
    const auto end = xml.find(closeTag, valStart);
    if (end == std::string_view::npos) {
        return {};
    }
    return std::string(xml.substr(valStart, end - valStart));
}

} // namespace

void UpnpDiscoveryManager::setDiscoveryEnabled(bool enabled) noexcept {
    discoveryEnabled_ = enabled;
    if (!enabled) {
        socketOpen_ = false;
        activeInterface_.clear();
        activeSubnet_.clear();
    }
}

Result<void> UpnpDiscoveryManager::beginLocalSearch(std::string_view interfaceName,
                                                    std::string_view subnetDescription) {
    if (!discoveryEnabled_) {
        socketOpen_ = false;
        return Result<void>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                           "error.upnp.disabled", "UPnP/DLNA discovery is disabled",
                                           false));
    }
    if (interfaceName.empty() || subnetDescription.empty()) {
        return Result<void>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.upnp.missing_interface",
                      "Network interface and subnet must be specified", false));
    }
    activeInterface_ = std::string(interfaceName);
    activeSubnet_ = std::string(subnetDescription);
    socketOpen_ = true;
    return Result<void>::ok();
}

bool UpnpDiscoveryManager::isPrivateLanIpv4(std::string_view ip) noexcept {
    unsigned int octets[4]{};
    std::size_t pos = 0;
    for (int i = 0; i < 4; ++i) {
        const auto dot = ip.find('.', pos);
        if (i < 3 && dot == std::string_view::npos) {
            return false;
        }
        if (i == 3 && dot != std::string_view::npos) {
            return false;
        }
        const std::string_view part = (i < 3) ? ip.substr(pos, dot - pos) : ip.substr(pos);
        if (part.empty()) {
            return false;
        }
        unsigned int val = 0;
        const auto res = std::from_chars(part.data(), part.data() + part.size(), val);
        if (res.ec != std::errc{} || res.ptr != part.data() + part.size() || val > 255) {
            return false;
        }
        octets[i] = val;
        pos = dot + 1;
    }

    if (octets[0] == 10 || octets[0] == 127) {
        return true;
    }
    if (octets[0] == 172 && octets[1] >= 16 && octets[1] <= 31) {
        return true;
    }
    if (octets[0] == 192 && octets[1] == 168) {
        return true;
    }
    if (octets[0] == 169 && octets[1] == 254) {
        return true;
    }
    return false;
}

Result<UpnpDeviceInfo>
UpnpDiscoveryManager::parseSsdpAndDeviceXml(std::string_view sourceIp, std::string_view locationUrl,
                                            std::string_view deviceXml) const {
    if (!discoveryEnabled_) {
        return Result<UpnpDeviceInfo>::err(makeError(ErrorCode::PlatformPermissionDenied,
                                                     "error.upnp.disabled",
                                                     "UPnP/DLNA discovery is disabled", false));
    }
    if (!isPrivateLanIpv4(sourceIp)) {
        return Result<UpnpDeviceInfo>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.upnp.non_local_source",
                      "Ignored SSDP response from non-private IP address", false));
    }
    auto urlRes = domain::playback::NetworkUrl::parse(locationUrl);
    if (urlRes.isErr()) {
        return Result<UpnpDeviceInfo>::err(urlRes.error());
    }
    if (deviceXml.size() > kMaxXmlBytes || containsDtdOrEntity(deviceXml) ||
        exceedsMaxXmlDepth(deviceXml, kMaxXmlDepth)) {
        return Result<UpnpDeviceInfo>::err(
            makeError(ErrorCode::PersistenceCorruptData, "error.upnp.unsafe_xml",
                      "Rejected unsafe or oversized UPnP XML", false));
    }

    UpnpDeviceInfo info;
    info.sourceIp = std::string(sourceIp);
    info.locationUrl = urlRes.value().rawNormalized;
    info.friendlyName = extractTagValue(deviceXml, "<friendlyName>", "</friendlyName>");
    info.usn = extractTagValue(deviceXml, "<UDN>", "</UDN>");
    if (info.friendlyName.empty()) {
        info.friendlyName = urlRes.value().host;
    }
    return Result<UpnpDeviceInfo>::ok(std::move(info));
}

Result<std::vector<UpnpMediaItem>>
UpnpDiscoveryManager::parseDidlLiteXml(std::string_view didlXml) const {
    if (!discoveryEnabled_) {
        return Result<std::vector<UpnpMediaItem>>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.upnp.disabled",
                      "UPnP/DLNA discovery is disabled", false));
    }
    if (didlXml.size() > kMaxXmlBytes || containsDtdOrEntity(didlXml) ||
        exceedsMaxXmlDepth(didlXml, kMaxXmlDepth)) {
        return Result<std::vector<UpnpMediaItem>>::err(
            makeError(ErrorCode::PersistenceCorruptData, "error.upnp.unsafe_xml",
                      "Rejected unsafe or oversized DIDL-Lite XML", false));
    }

    std::vector<UpnpMediaItem> items;
    std::size_t pos = 0;
    while (pos < didlXml.size()) {
        const auto itemStart = didlXml.find("<item", pos);
        if (itemStart == std::string_view::npos) {
            break;
        }
        const auto itemEnd = didlXml.find("</item>", itemStart);
        if (itemEnd == std::string_view::npos) {
            break;
        }
        const std::string_view block = didlXml.substr(itemStart, itemEnd - itemStart);
        const std::string title = extractTagValue(block, "<dc:title>", "</dc:title>");
        const std::string resUrl = extractTagValue(block, "<res>", "</res>");
        auto urlRes = domain::playback::NetworkUrl::parse(resUrl);
        if (urlRes.isOk()) {
            UpnpMediaItem item;
            item.id = std::to_string(items.size() + 1);
            item.title = title.empty() ? "Untitled" : title;
            item.streamUrl = urlRes.value().rawNormalized;
            items.push_back(std::move(item));
        }
        pos = itemEnd + 7;
    }
    return Result<std::vector<UpnpMediaItem>>::ok(std::move(items));
}

std::string_view UpnpDiscoveryManager::platformPermissionNote() noexcept {
    return "Local network discovery requires macOS Local Network permission or Android "
           "CHANGE_WIFI_MULTICAST_STATE.";
}

} // namespace aurora::catalog
