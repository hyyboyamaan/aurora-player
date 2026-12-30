#include "aurora/domain/playback/ColorPipeline.hpp"

#include <cctype>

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

bool SourceColorInfo::isHdr() const noexcept {
    const auto g = toLowerAscii(gamma);
    const auto p = toLowerAscii(primaries);
    return g == "pq" || g == "smpte-st-2084" || g == "hlg" || g == "arib-std-b67" || p == "bt.2020";
}

ColorRange ColorPipeline::parseColorRange(std::string_view value) noexcept {
    const auto lower = toLowerAscii(value);
    if (lower == "limited" || lower == "tv" || lower == "mpeg") {
        return ColorRange::Limited;
    }
    if (lower == "full" || lower == "pc" || lower == "jpeg") {
        return ColorRange::Full;
    }
    return ColorRange::Unknown;
}

std::vector<std::pair<std::string, std::string>>
ColorPipeline::mpvColorOptions(const SourceColorInfo& source, HdrToneMapMode mode,
                               bool displayHdrCapable) noexcept {
    std::vector<std::pair<std::string, std::string>> opts;
    const bool toneMapToSdr =
        source.isHdr() && (!displayHdrCapable || mode == HdrToneMapMode::ForceSdrToneMap);
    if (toneMapToSdr) {
        opts.emplace_back("tone-mapping", "bt.2446a");
        opts.emplace_back("target-colorspace-hint", "no");
    } else if (source.isHdr() && displayHdrCapable && mode == HdrToneMapMode::Auto) {
        opts.emplace_back("target-colorspace-hint", "yes");
    } else {
        opts.emplace_back("target-colorspace-hint", "no");
    }

    if (source.range == ColorRange::Full) {
        opts.emplace_back("video-output-levels", "full");
    } else if (source.range == ColorRange::Limited) {
        opts.emplace_back("video-output-levels", "limited");
    }
    return opts;
}

} // namespace aurora::domain::playback
