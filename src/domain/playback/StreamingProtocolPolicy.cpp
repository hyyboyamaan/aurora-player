#include "aurora/domain/playback/StreamingProtocolPolicy.hpp"

#include <cctype>
#include <sstream>

namespace aurora::domain::playback {

namespace {

std::string toLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char ch : s) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
    }
    return out;
}

std::string trimAscii(std::string_view s) {
    std::size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) {
        ++a;
    }
    std::size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) {
        --b;
    }
    return std::string(s.substr(a, b - a));
}

} // namespace

std::string StreamingProtocolPolicy::mpvProtocolWhitelist() const {
    if (rtspEnabled_) {
        return "http,https,tls,tcp,crypto,hls,rtsp,rtp,udp";
    }
    return "http,https,tls,tcp,crypto,hls";
}

bool StreamingProtocolPolicy::isSchemeAllowed(std::string_view scheme) const noexcept {
    const auto lower = toLowerAscii(scheme);
    if (lower == "http" || lower == "https") {
        return true;
    }
    if (lower == "rtsp") {
        return rtspEnabled_;
    }
    return false;
}

bool StreamingProtocolPolicy::isLiveHlsPlaylist(std::string_view m3u8Content) noexcept {
    if (m3u8Content.find("#EXTM3U") == std::string_view::npos) {
        return false;
    }
    if (m3u8Content.find("#EXT-X-STREAM-INF") != std::string_view::npos) {
        return false; // Master playlist; check media playlist for ENDLIST.
    }
    return m3u8Content.find("#EXT-X-ENDLIST") == std::string_view::npos;
}

std::vector<StreamVariantInfo>
StreamingProtocolPolicy::parseHlsMasterVariants(std::string_view m3u8Content) {
    std::vector<StreamVariantInfo> variants;
    std::istringstream iss{std::string(m3u8Content)};
    std::string line;
    std::optional<StreamVariantInfo> pending;

    while (std::getline(iss, line)) {
        const std::string t = trimAscii(line);
        if (t.empty()) {
            continue;
        }
        if (t.rfind("#EXT-X-STREAM-INF:", 0) == 0) {
            StreamVariantInfo info;
            if (const auto bwPos = t.find("BANDWIDTH="); bwPos != std::string::npos) {
                try {
                    info.bandwidthBps = std::stoll(t.substr(bwPos + 10));
                } catch (...) {
                    info.bandwidthBps = 0;
                }
            }
            if (const auto resPos = t.find("RESOLUTION="); resPos != std::string::npos) {
                const auto start = resPos + 11;
                const auto end = t.find(',', start);
                info.resolution =
                    (end == std::string::npos) ? t.substr(start) : t.substr(start, end - start);
            }
            pending = std::move(info);
            continue;
        }
        if (t[0] != '#' && pending.has_value()) {
            pending->uri = t;
            variants.push_back(std::move(*pending));
            pending.reset();
        }
    }
    return variants;
}

} // namespace aurora::domain::playback
