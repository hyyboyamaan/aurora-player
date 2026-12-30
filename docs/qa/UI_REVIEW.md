# UI Visual & Motion Review Checklist (Slice 148)

## 1. Design Token & Visual Consistency Audit

| Check | Scope | Result | Automated Gate |
|---|---|---|---|
| Color roles & surface contrast | Light, Dark, High-Contrast themes (`Theme.cpp`) | **PASS** | `policy.check_contrast` |
| Zero hardcoded colors/spacing/radii | All `src/ui/qml/*.qml` and `components/*.qml` | **PASS** | `policy.lint_qml_tokens` |
| QML type & import hygiene | `aurora_desktop` QML modules | **PASS** | `qmllint` (`0 warnings`) |
| Focus, hover, pressed, disabled states | `AuroraButton`, `AuroraIconButton`, `AuroraToggle`, `AuroraSlider`, `AuroraMenuItem` | **PASS** | `ui.qml_components`, `ui.a11y` |
| Empty & error states | `LibraryScreen`, `PluginsSettingsPage`, `OnboardingSheet`, `AuroraBanner` | **PASS** | `ui.error_ui`, `ui.plugin_ui`, `ui.onboarding` |

## 2. Motion & Reduced-Motion Policy Audit

- **Animation Inventory:** Only `PlayerScreen.qml` overlay opacity fades (`Behavior on opacity`) use `NumberAnimation` (`duration: Theme.motionNormalMs`, `<= 250 ms`); zero motion over the video surface beyond fades.
- **Reduced Motion:** `Theme::motionReduced()` honors both `Theme::reducedMotionSetting` and OS `QAccessibilityHints::motionPreference()`, zeroing `motionFastMs`, `motionNormalMs`, and `motionSlowMs` (`ui.reduced_motion` verified).

## 3. Multi-Size x Multi-Theme Matrix

| Screen | Compact (320dp) | Medium (800px) | Expanded (1920px) | Light / Dark / High-Contrast |
|---|---|---|---|---|
| `PlayerScreen.qml` | Pass (responsive controls) | Pass | Pass | Pass |
| `LibraryScreen.qml` | Pass (virtualized list) | Pass | Pass | Pass |
| `SettingsScreen.qml` | Pass | Pass | Pass | Pass |
| `PluginsSettingsPage.qml` | Pass | Pass | Pass | Pass |
| `OnboardingSheet.qml` | Pass | Pass | Pass | Pass |
| `TvPlayerShell.qml` | N/A (10-ft TV) | Pass | Pass | Pass |
