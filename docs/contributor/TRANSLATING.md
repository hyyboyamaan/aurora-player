# Translating Aurora Player (Slice 144)

## 1. Workflow & Hosting

- Source strings live in QML (`qsTr(...)`) and C++ (`LocalizationManager` / `tr(...)`), with `translations/aurora_en.ts` as the English reference.
- Community translations are submitted via GitHub Pull Requests against `translations/aurora_<lang>.ts` (compatible with Weblate/Qt Linguist).
- **String Freeze Policy:** UI strings freeze `7 days` before each release candidate so translators have a stable target.

## 2. RTL & Scrubber Direction Policy

- UI chrome, menus, and text layouts mirror automatically in RTL locales (`ar`, `he`).
- **Media Timeline / Seek Scrubber Policy:** Playback timelines and seek bars intentionally remain **left-to-right (LTR)** (`0:00` -> duration) in all locales, matching standard media-player UX conventions.

## 3. Verification

Run locally:
```powershell
python tools/scripts/check-translations.py
ctest --preset dev-debug -R "^(app\.i18n|app\.locale)$" --output-on-failure
```
