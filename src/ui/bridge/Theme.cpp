#include "aurora/ui/bridge/Theme.hpp"

#include "aurora/ui/bridge/DesignTokensData.hpp"

#include <QtGlobal>
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QAccessibilityHints>
#endif
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStyleHints>
#include <algorithm>
#include <array>
#include <cmath>

namespace aurora::ui::bridge {

namespace {

const tokens::PaletteTokens& resolvePalette(const QString& effective) noexcept {
    if (effective == QLatin1String("light")) {
        return tokens::kLightPalette;
    }
    if (effective == QLatin1String("highContrast")) {
        return tokens::kHighContrastPalette;
    }
    return tokens::kDarkPalette;
}

} // namespace

Theme::Theme(QObject* parent) : QObject(parent) {
    if (auto* hints = QGuiApplication::styleHints()) {
        connect(hints, &QStyleHints::colorSchemeChanged, this, [this]() {
            if (themeMode_ == QLatin1String("system")) {
                emit themeChanged();
                emit densityChanged();
            }
        });
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        if (const auto* a11y = hints->accessibility()) {
            connect(a11y, &QAccessibilityHints::contrastPreferenceChanged, this, [this]() {
                if (themeMode_ == QLatin1String("system")) {
                    emit themeChanged();
                    emit densityChanged();
                }
            });
            connect(a11y, &QAccessibilityHints::motionPreferenceChanged, this,
                    [this]() { emit motionChanged(); });
        }
#endif
    }
}

void Theme::setThemeMode(const QString& mode) {
    QString normalized = QStringLiteral("system");
    if (mode == QLatin1String("light")) {
        normalized = QStringLiteral("light");
    } else if (mode == QLatin1String("dark")) {
        normalized = QStringLiteral("dark");
    } else if (mode == QLatin1String("highContrast") || mode == QLatin1String("high-contrast")) {
        normalized = QStringLiteral("highContrast");
    }
    if (themeMode_ != normalized) {
        themeMode_ = normalized;
        emit themeChanged();
        emit densityChanged();
    }
}

QString Theme::effectiveTheme() const noexcept {
    if (themeMode_ == QLatin1String("light") || themeMode_ == QLatin1String("dark") ||
        themeMode_ == QLatin1String("highContrast")) {
        return themeMode_;
    }
    if (const auto* hints = QGuiApplication::styleHints()) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
        if (const auto* a11y = hints->accessibility()) {
            if (a11y->contrastPreference() == Qt::ContrastPreference::HighContrast) {
                return QStringLiteral("highContrast");
            }
        }
#endif
        if (hints->colorScheme() == Qt::ColorScheme::Light) {
            return QStringLiteral("light");
        }
    }
    return QStringLiteral("dark");
}

void Theme::setReducedMotionSetting(bool reduced) {
    if (reducedMotionSetting_ != reduced) {
        reducedMotionSetting_ = reduced;
        emit motionChanged();
    }
}

bool Theme::motionReduced() const noexcept {
    if (reducedMotionSetting_) {
        return true;
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (const auto* hints = QGuiApplication::styleHints()) {
        if (const auto* a11y = hints->accessibility()) {
            return a11y->motionPreference() == Qt::MotionPreference::ReducedMotion;
        }
    }
#endif
    return false;
}

double Theme::density() const noexcept {
    if (densityOverride_.has_value()) {
        return *densityOverride_;
    }
    return static_cast<const tokens::PaletteTokens*>(activePalettePtr())->density;
}

void Theme::setDensityOverride(double multiplier) {
    if (!std::isfinite(multiplier)) {
        return;
    }
    const double clamped = std::clamp(multiplier, tokens::kDensityMin, tokens::kDensityMax);
    if (!densityOverride_.has_value() || *densityOverride_ != clamped) {
        densityOverride_ = clamped;
        emit densityChanged();
    }
}

void Theme::resetDensityOverride() {
    if (densityOverride_.has_value()) {
        densityOverride_.reset();
        emit densityChanged();
    }
}

QColor Theme::accentOverride() const noexcept {
    return colorOverrides_.value(QStringLiteral("accent"), QColor());
}

void Theme::setAccentOverride(const QColor& color) {
    if (!color.isValid()) {
        resetAccentOverride();
        return;
    }
    const QString key = QStringLiteral("accent");
    if (colorOverrides_.value(key) != color) {
        colorOverrides_.insert(key, color);
        emit themeChanged();
    }
}

void Theme::resetAccentOverride() {
    if (colorOverrides_.remove(QStringLiteral("accent")) > 0) {
        emit themeChanged();
    }
}

void Theme::applyUiSettings(const QString& themeMode, bool reducedMotion) {
    setThemeMode(themeMode);
    setReducedMotionSetting(reducedMotion);
}

bool Theme::applyThemeOverrideJson(const QString& jsonText) {
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(jsonText.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return false;
    }

    const QJsonObject obj = doc.object();
    static constexpr std::array<const char*, 10> kColorRoles{
        "surface", "surfaceVariant", "onSurface",    "accent",    "onAccent",
        "danger",  "onDanger",       "overlayScrim", "focusRing", "disabled",
    };

    bool colorsUpdated = false;
    for (const char* role : kColorRoles) {
        const QString key = QString::fromLatin1(role);
        if (!obj.contains(key)) {
            continue;
        }
        const QJsonValue v = obj.value(key);
        if (!v.isString()) {
            return false;
        }
        const QColor parsed(v.toString());
        if (!parsed.isValid()) {
            return false;
        }
        colorOverrides_.insert(key, parsed);
        colorsUpdated = true;
    }

    if (obj.contains(QStringLiteral("density"))) {
        const QJsonValue dv = obj.value(QStringLiteral("density"));
        if (!dv.isDouble()) {
            return false;
        }
        const double d = dv.toDouble();
        if (!std::isfinite(d) || d < tokens::kDensityMin || d > tokens::kDensityMax) {
            return false;
        }
        setDensityOverride(d);
    }

    if (colorsUpdated) {
        emit themeChanged();
    }
    return true;
}

void Theme::clearThemeOverrides() {
    const bool hadColors = !colorOverrides_.isEmpty();
    const bool hadDensity = densityOverride_.has_value();
    colorOverrides_.clear();
    densityOverride_.reset();
    if (hadColors) {
        emit themeChanged();
    }
    if (hadDensity) {
        emit densityChanged();
    }
}

const void* Theme::activePalettePtr() const noexcept {
    return &resolvePalette(effectiveTheme());
}

QColor Theme::resolveColorRole(const char* roleName, const char* fallbackHex) const noexcept {
    const QString key = QString::fromLatin1(roleName);
    if (const auto it = colorOverrides_.constFind(key); it != colorOverrides_.constEnd()) {
        return *it;
    }
    return QColor(QLatin1String(fallbackHex));
}

int Theme::scaleByDensity(int baseValue) const noexcept {
    return std::max(1, static_cast<int>(qRound(static_cast<double>(baseValue) * density())));
}

QColor Theme::surface() const noexcept {
    return resolveColorRole("surface",
                            static_cast<const tokens::PaletteTokens*>(activePalettePtr())->surface);
}
QColor Theme::surfaceVariant() const noexcept {
    return resolveColorRole(
        "surfaceVariant",
        static_cast<const tokens::PaletteTokens*>(activePalettePtr())->surfaceVariant);
}
QColor Theme::onSurface() const noexcept {
    return resolveColorRole(
        "onSurface", static_cast<const tokens::PaletteTokens*>(activePalettePtr())->onSurface);
}
QColor Theme::accent() const noexcept {
    return resolveColorRole("accent",
                            static_cast<const tokens::PaletteTokens*>(activePalettePtr())->accent);
}
QColor Theme::onAccent() const noexcept {
    return resolveColorRole(
        "onAccent", static_cast<const tokens::PaletteTokens*>(activePalettePtr())->onAccent);
}
QColor Theme::danger() const noexcept {
    return resolveColorRole("danger",
                            static_cast<const tokens::PaletteTokens*>(activePalettePtr())->danger);
}
QColor Theme::onDanger() const noexcept {
    return resolveColorRole(
        "onDanger", static_cast<const tokens::PaletteTokens*>(activePalettePtr())->onDanger);
}
QColor Theme::overlayScrim() const noexcept {
    return resolveColorRole(
        "overlayScrim",
        static_cast<const tokens::PaletteTokens*>(activePalettePtr())->overlayScrim);
}
QColor Theme::focusRing() const noexcept {
    return resolveColorRole(
        "focusRing", static_cast<const tokens::PaletteTokens*>(activePalettePtr())->focusRing);
}
QColor Theme::disabled() const noexcept {
    return resolveColorRole(
        "disabled", static_cast<const tokens::PaletteTokens*>(activePalettePtr())->disabled);
}

int Theme::spacingXs() const noexcept {
    return scaleByDensity(tokens::kSpacingXs);
}
int Theme::spacingSm() const noexcept {
    return scaleByDensity(tokens::kSpacingSm);
}
int Theme::spacingMd() const noexcept {
    return scaleByDensity(tokens::kSpacingMd);
}
int Theme::spacingLg() const noexcept {
    return scaleByDensity(tokens::kSpacingLg);
}
int Theme::spacingXl() const noexcept {
    return scaleByDensity(tokens::kSpacingXl);
}

int Theme::radiusNone() const noexcept {
    return tokens::kRadiusNone;
}
int Theme::radiusSm() const noexcept {
    return scaleByDensity(tokens::kRadiusSm);
}
int Theme::radiusMd() const noexcept {
    return scaleByDensity(tokens::kRadiusMd);
}
int Theme::radiusLg() const noexcept {
    return scaleByDensity(tokens::kRadiusLg);
}
int Theme::radiusPill() const noexcept {
    return tokens::kRadiusPill;
}

int Theme::elevationNone() const noexcept {
    return tokens::kElevationNone;
}
int Theme::elevationSm() const noexcept {
    return tokens::kElevationSm;
}
int Theme::elevationMd() const noexcept {
    return tokens::kElevationMd;
}
int Theme::elevationLg() const noexcept {
    return tokens::kElevationLg;
}

QString Theme::fontFamily() const noexcept {
    return QString::fromUtf8(tokens::kFontFamily);
}
int Theme::fontSizeXs() const noexcept {
    return tokens::kFontSizeXs;
}
int Theme::fontSizeSm() const noexcept {
    return tokens::kFontSizeSm;
}
int Theme::fontSizeMd() const noexcept {
    return tokens::kFontSizeMd;
}
int Theme::fontSizeLg() const noexcept {
    return tokens::kFontSizeLg;
}
int Theme::fontSizeXl() const noexcept {
    return tokens::kFontSizeXl;
}
int Theme::fontWeightRegular() const noexcept {
    return tokens::kFontWeightRegular;
}
int Theme::fontWeightMedium() const noexcept {
    return tokens::kFontWeightMedium;
}
int Theme::fontWeightBold() const noexcept {
    return tokens::kFontWeightBold;
}

int Theme::iconSizeSm() const noexcept {
    return scaleByDensity(tokens::kIconSizeSm);
}
int Theme::iconSizeMd() const noexcept {
    return scaleByDensity(tokens::kIconSizeMd);
}
int Theme::iconSizeLg() const noexcept {
    return scaleByDensity(tokens::kIconSizeLg);
}

int Theme::motionFastMs() const noexcept {
    return motionReduced() ? tokens::kMotionReducedMs : tokens::kMotionFastMs;
}
int Theme::motionNormalMs() const noexcept {
    return motionReduced() ? tokens::kMotionReducedMs : tokens::kMotionNormalMs;
}
int Theme::motionSlowMs() const noexcept {
    return motionReduced() ? tokens::kMotionReducedMs : tokens::kMotionSlowMs;
}
QString Theme::motionEasingStandard() const noexcept {
    return QString::fromUtf8(tokens::kMotionEasingStandard);
}
QString Theme::motionEasingDecelerate() const noexcept {
    return QString::fromUtf8(tokens::kMotionEasingDecelerate);
}
QString Theme::motionEasingAccelerate() const noexcept {
    return QString::fromUtf8(tokens::kMotionEasingAccelerate);
}

int Theme::minTargetSize() const noexcept {
    return scaleByDensity(tokens::kMinInteractiveTarget);
}

} // namespace aurora::ui::bridge
