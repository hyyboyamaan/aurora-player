#include "aurora/domain/playback/DecodePathInfo.hpp"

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

} // namespace

std::string_view HwdecDiagnostics::mpvHwdecOption(HwdecPolicy policy) noexcept {
    switch (policy) {
    case HwdecPolicy::AutoSafe:
        return "auto-safe";
    case HwdecPolicy::PreferHardware:
        return "auto";
    case HwdecPolicy::SoftwareOnly:
        return "no";
    }
    return "auto-safe";
}

DecodePathInfo HwdecDiagnostics::fromEngineProbe(std::string_view hwdecCurrent,
                                                 std::string_view videoCodec, std::int32_t width,
                                                 std::int32_t height,
                                                 std::vector<std::string> compiledApis,
                                                 std::string_view fallbackReason) {
    DecodePathInfo info;
    const std::string lowerApi = toLowerAscii(hwdecCurrent);
    info.isHardware =
        !lowerApi.empty() && lowerApi != "no" && lowerApi != "none" && lowerApi != "sw";
    info.activeApi = info.isHardware ? std::string(hwdecCurrent) : std::string("software");
    info.videoCodec = std::string(videoCodec);
    info.width = width;
    info.height = height;
    info.compiledApis = std::move(compiledApis);
    if (!info.isHardware) {
        info.fallbackReason = std::string(fallbackReason);
    }
    return info;
}

std::string HwdecDiagnostics::formatRedactedSummary(const DecodePathInfo& info) {
    std::ostringstream oss;
    oss << (info.isHardware ? "HW" : "SW") << " [" << info.activeApi << "] " << info.videoCodec
        << " " << info.width << "x" << info.height;
    if (!info.isHardware && !info.fallbackReason.empty()) {
        oss << " (" << info.fallbackReason << ")";
    }
    return oss.str();
}

} // namespace aurora::domain::playback
