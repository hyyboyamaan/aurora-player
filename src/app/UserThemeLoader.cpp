#include "aurora/app/UserThemeLoader.hpp"

#include "aurora/domain/errors/Error.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace aurora::app {

namespace {

using domain::errors::ErrorCode;
using domain::errors::makeError;
using domain::errors::Result;

[[nodiscard]] bool parseHexRgb(std::string_view hex, double& r, double& g, double& b) noexcept {
    if (hex.size() != 7 || hex[0] != '#') {
        return false;
    }
    auto hexVal = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') {
            return ch - '0';
        }
        if (ch >= 'a' && ch <= 'f') {
            return ch - 'a' + 10;
        }
        if (ch >= 'A' && ch <= 'F') {
            return ch - 'A' + 10;
        }
        return -1;
    };
    auto byteAt = [&](std::size_t idx) -> int {
        const int hi = hexVal(hex[idx]);
        const int lo = hexVal(hex[idx + 1]);
        return (hi < 0 || lo < 0) ? -1 : (hi * 16 + lo);
    };
    const int ri = byteAt(1), gi = byteAt(3), bi = byteAt(5);
    if (ri < 0 || gi < 0 || bi < 0) {
        return false;
    }
    r = static_cast<double>(ri) / 255.0;
    g = static_cast<double>(gi) / 255.0;
    b = static_cast<double>(bi) / 255.0;
    return true;
}

[[nodiscard]] double linearizeChannel(double c) noexcept {
    return (c <= 0.03928) ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
}

[[nodiscard]] double relativeLuminance(std::string_view hex) noexcept {
    double r = 0, g = 0, b = 0;
    if (!parseHexRgb(hex, r, g, b)) {
        return -1.0;
    }
    return 0.2126 * linearizeChannel(r) + 0.7152 * linearizeChannel(g) +
           0.0722 * linearizeChannel(b);
}

[[nodiscard]] bool extractStringField(std::string_view json, std::string_view key,
                                      std::string& out) {
    const std::string needle = "\"" + std::string(key) + "\"";
    const auto pos = json.find(needle);
    if (pos == std::string_view::npos) {
        return false;
    }
    const auto colon = json.find(':', pos + needle.size());
    if (colon == std::string_view::npos) {
        return false;
    }
    const auto q1 = json.find('"', colon + 1);
    if (q1 == std::string_view::npos) {
        return false;
    }
    const auto q2 = json.find('"', q1 + 1);
    if (q2 == std::string_view::npos) {
        return false;
    }
    out.assign(json.substr(q1 + 1, q2 - q1 - 1));
    return true;
}

} // namespace

double densityMultiplier(ThemeDensity density) noexcept {
    switch (density) {
    case ThemeDensity::Compact:
        return 0.8;
    case ThemeDensity::Comfortable:
        return 1.0;
    case ThemeDensity::Spacious:
        return 1.25;
    }
    return 1.0;
}

double computeContrastRatio(std::string_view hexFg, std::string_view hexBg) {
    const double l1 = relativeLuminance(hexFg);
    const double l2 = relativeLuminance(hexBg);
    if (l1 < 0.0 || l2 < 0.0) {
        return 0.0;
    }
    const double hi = std::max(l1, l2);
    const double lo = std::min(l1, l2);
    return (hi + 0.05) / (lo + 0.05);
}

Result<UserThemeSpec> parseAndValidateUserTheme(std::string_view jsonText,
                                                bool highContrastLocked) {
    if (highContrastLocked) {
        return Result<UserThemeSpec>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.theme.high_contrast_locked",
                      "High-Contrast theme cannot be overridden", false));
    }
    if (jsonText.empty() || jsonText.size() > kMaxThemeJsonBytes || jsonText.front() != '{') {
        return Result<UserThemeSpec>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.theme.invalid",
                      "Theme JSON is empty, oversized, or malformed", false));
    }
    if (jsonText.find("http://") != std::string_view::npos ||
        jsonText.find("https://") != std::string_view::npos ||
        jsonText.find("import ") != std::string_view::npos ||
        jsonText.find("QtQuick") != std::string_view::npos) {
        return Result<UserThemeSpec>::err(
            makeError(ErrorCode::PlatformPermissionDenied, "error.theme.unsafe_content",
                      "Theme JSON cannot contain URLs, scripts, or QML", false));
    }

    if (jsonText.find("\"version\": 1") == std::string_view::npos &&
        jsonText.find("\"version\":1") == std::string_view::npos) {
        return Result<UserThemeSpec>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                    "error.theme.unsupported_version",
                                                    "Theme version must equal 1", false));
    }

    UserThemeSpec spec;
    if (!extractStringField(jsonText, "name", spec.name) || spec.name.empty() ||
        spec.name.size() > 64) {
        return Result<UserThemeSpec>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                    "error.theme.invalid_name",
                                                    "Theme name missing or invalid", false));
    }
    (void)extractStringField(jsonText, "accent", spec.accentHex);
    (void)extractStringField(jsonText, "surface", spec.surfaceHex);
    (void)extractStringField(jsonText, "surfaceVariant", spec.surfaceVariantHex);
    (void)extractStringField(jsonText, "onSurface", spec.onSurfaceHex);

    std::string densityStr;
    if (extractStringField(jsonText, "density", densityStr)) {
        if (densityStr == "compact") {
            spec.density = ThemeDensity::Compact;
        } else if (densityStr == "spacious") {
            spec.density = ThemeDensity::Spacious;
        } else if (densityStr == "comfortable") {
            spec.density = ThemeDensity::Comfortable;
        } else {
            return Result<UserThemeSpec>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                        "error.theme.invalid_density",
                                                        "Unknown density token", false));
        }
    }

    double r = 0, g = 0, b = 0;
    if (!parseHexRgb(spec.accentHex, r, g, b) || !parseHexRgb(spec.surfaceHex, r, g, b) ||
        !parseHexRgb(spec.surfaceVariantHex, r, g, b) || !parseHexRgb(spec.onSurfaceHex, r, g, b)) {
        return Result<UserThemeSpec>::err(makeError(ErrorCode::ConfigurationInvalid,
                                                    "error.theme.invalid_color",
                                                    "Theme colors must be #RRGGBB hex", false));
    }

    if (computeContrastRatio(spec.onSurfaceHex, spec.surfaceHex) < 4.5) {
        return Result<UserThemeSpec>::err(
            makeError(ErrorCode::ConfigurationInvalid, "error.theme.low_contrast",
                      "onSurface/surface contrast below 4.5:1 WCAG AA", false));
    }

    return Result<UserThemeSpec>::ok(std::move(spec));
}

Result<void> UserThemeStore::addTheme(const UserThemeSpec& theme) {
    for (const auto& t : themes_) {
        if (t.name == theme.name) {
            return Result<void>::err(makeError(ErrorCode::ConfigurationInvalid,
                                               "error.theme.duplicate",
                                               "Theme with this name already exists", false));
        }
    }
    themes_.push_back(theme);
    return Result<void>::ok();
}

bool UserThemeStore::removeTheme(std::string_view name) {
    const auto oldSize = themes_.size();
    std::erase_if(themes_, [&](const UserThemeSpec& t) { return t.name == name; });
    return themes_.size() != oldSize;
}

} // namespace aurora::app
