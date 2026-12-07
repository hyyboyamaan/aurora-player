#pragma once

#include <QColor>
#include <QHash>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>
#include <optional>

namespace aurora::ui::bridge {

/// QML singleton exposing design tokens generated from src/ui/qml/theme/tokens.json.
/// Follows Qt 6.12 QStyleHints (colorScheme, accessibility contrast/motion) when in "system" mode,
/// and supports data-only token overrides (accent, color roles, UI density).
class Theme : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString themeMode READ themeMode WRITE setThemeMode NOTIFY themeChanged)
    Q_PROPERTY(QString effectiveTheme READ effectiveTheme NOTIFY themeChanged)
    Q_PROPERTY(bool reducedMotionSetting READ reducedMotionSetting WRITE setReducedMotionSetting
                   NOTIFY motionChanged)
    Q_PROPERTY(bool motionReduced READ motionReduced NOTIFY motionChanged)
    Q_PROPERTY(double density READ density WRITE setDensityOverride RESET resetDensityOverride
                   NOTIFY densityChanged)
    Q_PROPERTY(QColor accentOverride READ accentOverride WRITE setAccentOverride RESET
                   resetAccentOverride NOTIFY themeChanged)

    // Color roles (all overridable by theme or data-only user theme overrides)
    Q_PROPERTY(QColor surface READ surface NOTIFY themeChanged)
    Q_PROPERTY(QColor surfaceVariant READ surfaceVariant NOTIFY themeChanged)
    Q_PROPERTY(QColor onSurface READ onSurface NOTIFY themeChanged)
    Q_PROPERTY(QColor accent READ accent NOTIFY themeChanged)
    Q_PROPERTY(QColor onAccent READ onAccent NOTIFY themeChanged)
    Q_PROPERTY(QColor danger READ danger NOTIFY themeChanged)
    Q_PROPERTY(QColor onDanger READ onDanger NOTIFY themeChanged)
    Q_PROPERTY(QColor overlayScrim READ overlayScrim NOTIFY themeChanged)
    Q_PROPERTY(QColor focusRing READ focusRing NOTIFY themeChanged)
    Q_PROPERTY(QColor disabled READ disabled NOTIFY themeChanged)

    // Spacing scale (multiplied by active theme/override density)
    Q_PROPERTY(int spacingXs READ spacingXs NOTIFY densityChanged)
    Q_PROPERTY(int spacingSm READ spacingSm NOTIFY densityChanged)
    Q_PROPERTY(int spacingMd READ spacingMd NOTIFY densityChanged)
    Q_PROPERTY(int spacingLg READ spacingLg NOTIFY densityChanged)
    Q_PROPERTY(int spacingXl READ spacingXl NOTIFY densityChanged)

    // Radii
    Q_PROPERTY(int radiusNone READ radiusNone CONSTANT)
    Q_PROPERTY(int radiusSm READ radiusSm NOTIFY densityChanged)
    Q_PROPERTY(int radiusMd READ radiusMd NOTIFY densityChanged)
    Q_PROPERTY(int radiusLg READ radiusLg NOTIFY densityChanged)
    Q_PROPERTY(int radiusPill READ radiusPill CONSTANT)

    // Elevation
    Q_PROPERTY(int elevationNone READ elevationNone CONSTANT)
    Q_PROPERTY(int elevationSm READ elevationSm CONSTANT)
    Q_PROPERTY(int elevationMd READ elevationMd CONSTANT)
    Q_PROPERTY(int elevationLg READ elevationLg CONSTANT)

    // Typography scale
    Q_PROPERTY(QString fontFamily READ fontFamily CONSTANT)
    Q_PROPERTY(int fontSizeXs READ fontSizeXs CONSTANT)
    Q_PROPERTY(int fontSizeSm READ fontSizeSm CONSTANT)
    Q_PROPERTY(int fontSizeMd READ fontSizeMd CONSTANT)
    Q_PROPERTY(int fontSizeLg READ fontSizeLg CONSTANT)
    Q_PROPERTY(int fontSizeXl READ fontSizeXl CONSTANT)
    Q_PROPERTY(int fontWeightRegular READ fontWeightRegular CONSTANT)
    Q_PROPERTY(int fontWeightMedium READ fontWeightMedium CONSTANT)
    Q_PROPERTY(int fontWeightBold READ fontWeightBold CONSTANT)

    // Icon sizes (multiplied by active theme/override density)
    Q_PROPERTY(int iconSizeSm READ iconSizeSm NOTIFY densityChanged)
    Q_PROPERTY(int iconSizeMd READ iconSizeMd NOTIFY densityChanged)
    Q_PROPERTY(int iconSizeLg READ iconSizeLg NOTIFY densityChanged)

    // Motion durations & easings
    Q_PROPERTY(int motionFastMs READ motionFastMs NOTIFY motionChanged)
    Q_PROPERTY(int motionNormalMs READ motionNormalMs NOTIFY motionChanged)
    Q_PROPERTY(int motionSlowMs READ motionSlowMs NOTIFY motionChanged)
    Q_PROPERTY(QString motionEasingStandard READ motionEasingStandard CONSTANT)
    Q_PROPERTY(QString motionEasingDecelerate READ motionEasingDecelerate CONSTANT)
    Q_PROPERTY(QString motionEasingAccelerate READ motionEasingAccelerate CONSTANT)

    // Minimum interactive target size (multiplied by active theme/override density)
    Q_PROPERTY(int minTargetSize READ minTargetSize NOTIFY densityChanged)

  public:
    explicit Theme(QObject* parent = nullptr);

    [[nodiscard]] QString themeMode() const noexcept {
        return themeMode_;
    }
    void setThemeMode(const QString& mode);

    [[nodiscard]] QString effectiveTheme() const noexcept;

    [[nodiscard]] bool reducedMotionSetting() const noexcept {
        return reducedMotionSetting_;
    }
    void setReducedMotionSetting(bool reduced);
    [[nodiscard]] bool motionReduced() const noexcept;

    [[nodiscard]] double density() const noexcept;
    void setDensityOverride(double multiplier);
    void resetDensityOverride();

    [[nodiscard]] QColor accentOverride() const noexcept;
    void setAccentOverride(const QColor& color);
    void resetAccentOverride();

    [[nodiscard]] QColor surface() const noexcept;
    [[nodiscard]] QColor surfaceVariant() const noexcept;
    [[nodiscard]] QColor onSurface() const noexcept;
    [[nodiscard]] QColor accent() const noexcept;
    [[nodiscard]] QColor onAccent() const noexcept;
    [[nodiscard]] QColor danger() const noexcept;
    [[nodiscard]] QColor onDanger() const noexcept;
    [[nodiscard]] QColor overlayScrim() const noexcept;
    [[nodiscard]] QColor focusRing() const noexcept;
    [[nodiscard]] QColor disabled() const noexcept;

    [[nodiscard]] int spacingXs() const noexcept;
    [[nodiscard]] int spacingSm() const noexcept;
    [[nodiscard]] int spacingMd() const noexcept;
    [[nodiscard]] int spacingLg() const noexcept;
    [[nodiscard]] int spacingXl() const noexcept;

    [[nodiscard]] int radiusNone() const noexcept;
    [[nodiscard]] int radiusSm() const noexcept;
    [[nodiscard]] int radiusMd() const noexcept;
    [[nodiscard]] int radiusLg() const noexcept;
    [[nodiscard]] int radiusPill() const noexcept;

    [[nodiscard]] int elevationNone() const noexcept;
    [[nodiscard]] int elevationSm() const noexcept;
    [[nodiscard]] int elevationMd() const noexcept;
    [[nodiscard]] int elevationLg() const noexcept;

    [[nodiscard]] QString fontFamily() const noexcept;
    [[nodiscard]] int fontSizeXs() const noexcept;
    [[nodiscard]] int fontSizeSm() const noexcept;
    [[nodiscard]] int fontSizeMd() const noexcept;
    [[nodiscard]] int fontSizeLg() const noexcept;
    [[nodiscard]] int fontSizeXl() const noexcept;
    [[nodiscard]] int fontWeightRegular() const noexcept;
    [[nodiscard]] int fontWeightMedium() const noexcept;
    [[nodiscard]] int fontWeightBold() const noexcept;

    [[nodiscard]] int iconSizeSm() const noexcept;
    [[nodiscard]] int iconSizeMd() const noexcept;
    [[nodiscard]] int iconSizeLg() const noexcept;

    [[nodiscard]] int motionFastMs() const noexcept;
    [[nodiscard]] int motionNormalMs() const noexcept;
    [[nodiscard]] int motionSlowMs() const noexcept;
    [[nodiscard]] QString motionEasingStandard() const noexcept;
    [[nodiscard]] QString motionEasingDecelerate() const noexcept;
    [[nodiscard]] QString motionEasingAccelerate() const noexcept;

    [[nodiscard]] int minTargetSize() const noexcept;

    Q_INVOKABLE void applyUiSettings(const QString& themeMode, bool reducedMotion);
    Q_INVOKABLE bool applyThemeOverrideJson(const QString& jsonText);
    Q_INVOKABLE void clearThemeOverrides();

  signals:
    void themeChanged();
    void motionChanged();
    void densityChanged();

  private:
    const void* activePalettePtr() const noexcept;
    QColor resolveColorRole(const char* roleName, const char* fallbackHex) const noexcept;
    int scaleByDensity(int baseValue) const noexcept;

    QString themeMode_{QStringLiteral("system")};
    bool reducedMotionSetting_{false};
    std::optional<double> densityOverride_{};
    QHash<QString, QColor> colorOverrides_{};
};

} // namespace aurora::ui::bridge
