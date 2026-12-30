#include "aurora/domain/playback/SubtitleStyle.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace aurora::domain::playback {

namespace {

std::string sanitizeFontFamily(std::string_view family) {
    std::string out;
    for (char ch : family) {
        const auto uch = static_cast<unsigned char>(ch);
        if (uch >= 0x20 && uch != 0x7F && ch != ';' && ch != '\n' && ch != '\r') {
            out.push_back(ch);
        }
    }
    return out.empty() ? std::string("sans-serif") : out;
}

std::string sanitizeHexColor(std::string_view hex, std::string_view fallback) {
    if (hex.size() == 7 && hex[0] == '#') {
        bool ok = true;
        for (std::size_t i = 1; i < 7; ++i) {
            if (!std::isxdigit(static_cast<unsigned char>(hex[i]))) {
                ok = false;
                break;
            }
        }
        if (ok) {
            return std::string(hex);
        }
    }
    return std::string(fallback);
}

std::string formatRgbaHex(std::string_view rgbHex, double opacity01) {
    const double clamped = std::clamp(std::isfinite(opacity01) ? opacity01 : 0.0, 0.0, 1.0);
    const unsigned int alpha = static_cast<unsigned int>(std::lround(clamped * 255.0));
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02X%s", alpha,
                  sanitizeHexColor(rgbHex, "#000000").substr(1).c_str());
    return std::string(buf);
}

} // namespace

SubtitleStyle SubtitleStyleModel::sanitize(const SubtitleStyle& raw) {
    SubtitleStyle out;
    out.fontSizePx =
        std::clamp(raw.fontSizePx, SubtitleStyle::kMinFontSizePx, SubtitleStyle::kMaxFontSizePx);
    out.fontFamily = sanitizeFontFamily(raw.fontFamily);
    out.textColor = sanitizeHexColor(raw.textColor, "#FFFFFF");
    out.outlineColor = sanitizeHexColor(raw.outlineColor, "#000000");
    out.outlineSize = std::clamp(std::isfinite(raw.outlineSize) ? raw.outlineSize : 2.5, 0.0, 10.0);
    out.shadowOffset =
        std::clamp(std::isfinite(raw.shadowOffset) ? raw.shadowOffset : 1.5, 0.0, 10.0);
    out.backgroundColor = sanitizeHexColor(raw.backgroundColor, "#000000");
    out.backgroundOpacity =
        std::clamp(std::isfinite(raw.backgroundOpacity) ? raw.backgroundOpacity : 0.35, 0.0, 1.0);
    out.bottomMarginPx =
        std::clamp(raw.bottomMarginPx, SubtitleStyle::kMinMarginPx, SubtitleStyle::kMaxMarginPx);
    out.verticalPosition = std::clamp(raw.verticalPosition, 0, 100);
    out.overrideAssStyles = raw.overrideAssStyles;
    return out;
}

SubtitleStyle SubtitleStyleModel::fromPreset(SubtitleStylePreset preset) {
    SubtitleStyle s;
    switch (preset) {
    case SubtitleStylePreset::Default:
        break;
    case SubtitleStylePreset::HighContrast:
        s.fontSizePx = 48;
        s.textColor = "#FFFF00";
        s.outlineColor = "#000000";
        s.outlineSize = 4.0;
        s.backgroundOpacity = 0.80;
        break;
    case SubtitleStylePreset::LargeText:
        s.fontSizePx = 64;
        s.outlineSize = 3.5;
        s.backgroundOpacity = 0.50;
        break;
    }
    return s;
}

std::vector<std::pair<std::string, std::string>>
SubtitleStyleModel::toMpvProperties(const SubtitleStyle& style, int overlayClearancePx) {
    const auto s = sanitize(style);
    const int effectiveMargin =
        std::clamp(std::max(s.bottomMarginPx, overlayClearancePx), SubtitleStyle::kMinMarginPx,
                   SubtitleStyle::kMaxMarginPx);
    char outlineBuf[16];
    std::snprintf(outlineBuf, sizeof(outlineBuf), "%.2f", s.outlineSize);
    char shadowBuf[16];
    std::snprintf(shadowBuf, sizeof(shadowBuf), "%.2f", s.shadowOffset);

    return {
        {"sub-font-size", std::to_string(s.fontSizePx)},
        {"sub-font", s.fontFamily},
        {"sub-color", s.textColor},
        {"sub-border-color", s.outlineColor},
        {"sub-border-size", std::string(outlineBuf)},
        {"sub-shadow-offset", std::string(shadowBuf)},
        {"sub-back-color", formatRgbaHex(s.backgroundColor, s.backgroundOpacity)},
        {"sub-margin-y", std::to_string(effectiveMargin)},
        {"sub-pos", std::to_string(s.verticalPosition)},
        {"sub-ass-override", s.overrideAssStyles ? "force" : "no"},
    };
}

} // namespace aurora::domain::playback
