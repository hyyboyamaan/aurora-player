# Accessibility Baseline Audit 1 (Slice 055)

- **Scope**: Core desktop UI (`PlayerScreen.qml`, `SettingsScreen.qml`, `AuroraButton`, `AuroraIconButton`, `AuroraSlider`, `AuroraToggle`, `AuroraMenu`, `AuroraBanner`, `AuroraToast`, `AuroraDialog`, `AuroraListRow`, `AuroraQueuePanel`).
- **Automated Verification**: `ctest --preset dev-debug -R a11y` (`ui.a11y`).

## Findings & Fixes

| ID | Severity | Component / File | Finding | Resolution | Status |
|---|---|---|---|---|---|
| A11Y-01 | High | `AuroraDialog.qml` | `Tab`/`Backtab` could escape modal dialog and focus was not restored to the triggering item on close | Added `previousFocusItem` capture/restore and `Tab`/`Backtab` focus trap between `confirmButton` and `cancelButton` | Fixed |
| A11Y-02 | High | `PlayerScreen.qml` (`errorBanner`) | Missing fallback `accessibleName` triggered `AuroraBanner: missing required accessibleName` warning | Set `accessibleName: text !== "" ? text : qsTr("Playback error notification")` | Fixed |
| A11Y-03 | Medium | `PlayerScreen.qml` | Playback state/title labels lacked explicit `Accessible.role`/`Accessible.name`, and state/error announcements lacked a live-region target | Added `Accessible.StaticText` roles and `a11yLiveRegion` (`Accessible.AlertMessage`) | Fixed |
| A11Y-04 | Low | `AuroraDialog.qml`, `AuroraMenu.qml` | Verify screen-reader announcement phrasing across all themes (`light`, `dark`, `highContrast`) | Focus-ring contrast verified in `check-contrast.py` (`30` pairs); screen-reader phrasing deferred to live SR test | Open (Low) |

## Platform Screen-Reader Smoke Checks

| Platform / Screen Reader | Status | Notes |
|---|---|---|
| Windows — NVDA / Narrator | **BLOCKED** | Requires interactive screen-reader session; operator to supply smoke results |
| macOS — VoiceOver | **BLOCKED** | No macOS host in this environment |
| Linux — Orca | **BLOCKED** | Headless CI (`offscreen`) has no desktop AT-SPI session |
