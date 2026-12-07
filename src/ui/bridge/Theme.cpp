#include "aurora/ui/bridge/Theme.hpp"

#include "aurora/ui/bridge/DesignTokensData.hpp"

#include <QAccessibilityHints>
#include <QGuiApplication>
#include <QStyleHints>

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
            }
        });
        if (const auto* a11y = hints->accessibility()) {
            connect(a11y, &QAccessibilityHints::contrastPreferenceChanged, this, [this]() {
                if (themeMode_ == QLatin1String("system")) {
                    emit themeChanged();
                }
            });
            connect(a11y, &QAccessibilityHints::motionPreferenceChanged, this,
                    [this]() { emit motionChanged(); });
        }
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
    }
}

QString Theme::effectiveTheme() const noexcept {
    if (themeMode_ == QLatin1String("light") || themeMode_ == QLatin1String("dark") ||
        themeMode_ == QLatin1String("highContrast")) {
        return themeMode_;
    }
    if (const auto* hints = QGuiApplication::styleHints()) {
        if (const auto* a11y = hints->accessibility()) {
            if (a11y->contrastPreference() == Qt::ContrastPreference::HighContrast) {
                return QStringLiteral("highContrast");
            }
        }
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
    if (const auto* hints = QGuiApplication::styleHints()) {
        if (const auto* a11y = hints->accessibility()) {
            return a11y->motionPreference() == Qt::MotionPreference::ReducedMotion;
        }
    }
    return false;
}

void Theme::applyUiSettings(const QString& themeMode, bool reducedMotion) {
    setThemeMode(themeMode);
    setReducedMotionSetting(reducedMotion);
}

const void* Theme::activePalettePtr() const noexcept {
    return &resolvePalette(effectiveTheme());
}

QColor Theme::surface() const noexcept {
    return QColor(
        QLatin1String(static_cast<const tokens::PaletteTokens*>(activePalettePtr())->surface));
}
QColor Theme::surfaceVariant() const noexcept {
    return QColor(QLatin1String(
        static_cast<const tokens::PaletteTokens*>(activePalettePtr())->surfaceVariant));
}
QColor Theme::onSurface() const noexcept {
    return QColor(
        QLatin1String(static_cast<const tokens::PaletteTokens*>(activePalettePtr())->onSurface));
}
QColor Theme::accent() const noexcept {
    return QColor(
        QLatin1String(static_cast<const tokens::PaletteTokens*>(activePalettePtr())->accent));
}
QColor Theme::onAccent() const noexcept {
    return QColor(
        QLatin1String(static_cast<const tokens::PaletteTokens*>(activePalettePtr())->onAccent));
}
QColor Theme::danger() const noexcept {
    return QColor(
        QLatin1String(static_cast<const tokens::PaletteTokens*>(activePalettePtr())->danger));
}
QColor Theme::onDanger() const noexcept {
    return QColor(
        QLatin1String(static_cast<const tokens::PaletteTokens*>(activePalettePtr())->onDanger));
}
QColor Theme::overlayScrim() const noexcept {
    return QColor(
        QLatin1String(static_cast<const tokens::PaletteTokens*>(activePalettePtr())->overlayScrim));
}
QColor Theme::focusRing() const noexcept {
    return QColor(
        QLatin1String(static_cast<const tokens::PaletteTokens*>(activePalettePtr())->focusRing));
}
QColor Theme::disabled() const noexcept {
    return QColor(
        QLatin1String(static_cast<const tokens::PaletteTokens*>(activePalettePtr())->disabled));
}

int Theme::spacingXs() const noexcept {
    return tokens::kSpacingXs;
}
int Theme::spacingSm() const noexcept {
    return tokens::kSpacingSm;
}
int Theme::spacingMd() const noexcept {
    return tokens::kSpacingMd;
}
int Theme::spacingLg() const noexcept {
    return tokens::kSpacingLg;
}
int Theme::spacingXl() const noexcept {
    return tokens::kSpacingXl;
}

int Theme::radiusNone() const noexcept {
    return tokens::kRadiusNone;
}
int Theme::radiusSm() const noexcept {
    return tokens::kRadiusSm;
}
int Theme::radiusMd() const noexcept {
    return tokens::kRadiusMd;
}
int Theme::radiusLg() const noexcept {
    return tokens::kRadiusLg;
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
    return tokens::kIconSizeSm;
}
int Theme::iconSizeMd() const noexcept {
    return tokens::kIconSizeMd;
}
int Theme::iconSizeLg() const noexcept {
    return tokens::kIconSizeLg;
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
    return tokens::kMinInteractiveTarget;
}

} // namespace aurora::ui::bridge
