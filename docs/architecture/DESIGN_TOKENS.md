# Aurora Player — Design Tokens & Themes

## 1. Single Source of Truth

All color palettes, spacing, radii, elevation, typography, icon sizes, motion durations/easings, and minimum interactive target sizes live in one JSON file:

- [`src/ui/qml/theme/tokens.json`](../../src/ui/qml/theme/tokens.json)

Two consumers read this file directly:
1. **Build-time C++ code generator** (`tools/scripts/generate-tokens.py`, invoked by `apps/desktop/CMakeLists.txt`) generates `DesignTokensData.hpp` for the `Theme` QML singleton (`aurora::ui::bridge::Theme`, registered in `Aurora.Ui 1.0`).
2. **WCAG contrast checker** (`tools/scripts/check-contrast.py`) validates every foreground/background pair declared in `contrastChecks` across all three themes (`light`, `dark`, `highContrast`).

No hex color values or scale literals are duplicated in QML.

## 2. Token Categories

- **Color roles**: `surface`, `surfaceVariant`, `onSurface`, `accent`, `onAccent`, `danger`, `onDanger`, `overlayScrim`, `focusRing`, `disabled` (all overridable per theme or via `Theme.accentOverride` / `Theme.applyThemeOverrideJson(...)`).
- **Density**: `density` (`NOTIFY densityChanged`; `1.0` in `light`/`dark`, `1.15` in `highContrast`, overridable in `[0.75, 1.5]`) scales `spacing*`, `radiusSm`..`radiusLg`, `iconSize*`, and `minTargetSize`.
- **Spacing**: `spacingXs`, `spacingSm`, `spacingMd`, `spacingLg`, `spacingXl`.
- **Radii**: `radiusNone`, `radiusSm`, `radiusMd`, `radiusLg`, `radiusPill`.
- **Elevation**: `elevationNone`, `elevationSm`, `elevationMd`, `elevationLg`.
- **Typography**: `fontFamily` (system fallback list, no bundled font files), `fontSizeXs`..`fontSizeXl`, `fontWeightRegular`, `fontWeightMedium`, `fontWeightBold`.
- **Icon sizes**: `iconSizeSm`, `iconSizeMd`, `iconSizeLg`.
- **Motion**: `motionFastMs`, `motionNormalMs`, `motionSlowMs`, `motionReduced` (`motionFastMs`/`NormalMs`/`SlowMs` resolve to `0` when `motionReduced` is `true`), `motionEasingStandard`, `motionEasingDecelerate`, `motionEasingAccelerate`.
- **Interactive target**: `minTargetSize` (`44` dp).

## 3. System Detection (Qt 6.12) & Persistence

- **System color scheme & contrast**: `Theme` tracks `QGuiApplication::styleHints()->colorScheme()` (`colorSchemeChanged`) and `QGuiApplication::styleHints()->accessibility()->contrastPreference()` (`contrastPreferenceChanged`) when `themeMode == "system"`.
- **Reduced motion**: `Theme::motionReduced()` combines `UiSettings::reducedMotion` (`ui.reducedMotion` in `ISettingsStore`) with Qt 6.12's `QGuiApplication::styleHints()->accessibility()->motionPreference()` (`Qt::MotionPreference::ReducedMotion`, `motionPreferenceChanged`).
- **Persistence**: `UiSettings::theme` (`system`, `light`, `dark`, `highContrast`) and `UiSettings::reducedMotion` (`bool`) persist via `ISettingsStore` and apply live via `Theme.applyUiSettings(...)`.

## 4. How to Add a Token

1. Add the value to `src/ui/qml/theme/tokens.json` (in all three `themes` if it is a color role, plus `contrastChecks` if it pairs foreground/background).
2. Update `tools/scripts/generate-tokens.py` to emit the constant into `DesignTokensData.hpp`.
3. Expose the `Q_PROPERTY` and getter in `src/ui/bridge/include/aurora/ui/bridge/Theme.hpp` and `src/ui/bridge/Theme.cpp`.
4. Run `python tools/scripts/check-contrast.py`, `python tools/scripts/lint-qml-tokens.py`, `tools/scripts/lint.ps1 -QmlOnly -BuildDir build/dev-debug`, and `ctest --preset dev-debug --output-on-failure`.
