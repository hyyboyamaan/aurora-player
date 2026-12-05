# Project Identity & Naming Rules

- **Current Codename**: `Aurora Player`
- **Status**: **provisional** (temporary engineering codename only; not a final product name)
- **Reverse-Domain App ID (Placeholder)**: `org.example.aurora` (provisional)

## 1. Codename Status

`"Aurora Player"` (provisional codename) is strictly a temporary working identifier used during early engineering slices. It must **not** be treated as a finalized brand, trademarked name, or public release identity. Every user-facing or documentation reference to `"Aurora Player"` (provisional codename) must clearly indicate its provisional status until a final name is selected and approved.

## 2. Name-Selection Checklist

Before any candidate final name is adopted, all items below must be evaluated and recorded (without making legal conclusions in engineering docs):

1. **Trademark Search**: Screen candidate marks in USPTO, EUIPO, and WIPO Global Brand Database for conflicts in software/media-player classes (e.g., Nice Class 9).
2. **Domain & Package-Name Availability**:
   - Primary web domain(s)
   - GitHub organization / repository slug
   - Flathub application ID
   - Google Play Store application ID
   - `winget` package identifier
   - Homebrew cask/formula name
3. **Search-Engine Collision Check**: Verify the name is distinguishable in search results and does not collide with active media software, malware, or unrelated brands.
4. **Pronounceability**: Easy to pronounce and spell across primary target languages.
5. **Localization Problems**: Screen for unintended meanings, offensive slang, or awkward transliterations in target locales.

## 3. Reverse-Domain App ID Policy

- **Placeholder ID**: `org.example.aurora` (provisional).
- **Single Source of Truth**: The reverse-domain application ID and display name **must** be defined in **one** CMake variable (e.g., `AURORA_APP_ID` / `AURORA_DISPLAY_NAME` in the root `CMakeLists.txt`), and propagated to platform manifests, desktop entries, QML metadata, and persistence paths from that single variable so a rename is a one-line change.
- Do not hardcode `org.example.aurora` or `"Aurora Player"` (provisional codename) across multiple build or manifest files.

## 4. Prohibited Branding & Endorsement Claims

- **Strictly Prohibited**:
  - Using the VLC logo, traffic cone imagery, or any cone-inspired branding.
  - Using iconography, color schemes, or trade dress confusingly similar to VLC, VideoLAN, mpv, or other existing media players.
  - Any wording, metadata, or UI copy implying endorsement by, affiliation with, or official relationship to VideoLAN, VLC, mpv, or Qt.

## 5. Asset Rules

- Only **original** assets created for the project or **properly licensed** third-party icons, fonts, and graphics may be added to the repository.
- Every asset added to the repository **must** have its **license**, **author/origin**, and **source URL** recorded in [`docs/ASSETS.md`](ASSETS.md) in the same commit that introduces the asset.
- Media sample files (audio/video/subtitles) must never be committed.

## 6. Rename Procedure

When replacing `"Aurora Player"` (provisional codename) and `org.example.aurora` (provisional) with the finalized name and app ID, update every location listed below (keep this list current as new slices add references):

1. **Root CMake & Build**:
   - `CMakeLists.txt` (`project(...)`, single app-ID variable)
2. **Source Code**:
   - `src/domain/include/aurora/domain/BuildInfo.hpp` (`kAppName`)
   - `src/domain/BuildInfo.cpp`
   - `src/app/main.cpp`
   - `src/playback/include/aurora/playback/PlaybackEngine.hpp` (if namespace/branding changes)
   - `tests/domain/test_build_info.cpp`
3. **Documentation**:
   - `README.md`
   - `AGENTS.md`
   - `docs/PRODUCT_CHARTER.md`
   - `docs/IDENTITY.md`
   - `docs/ASSETS.md`
   - `docs/architecture/README.md` and ADRs (`docs/architecture/adr/*.md`)
4. **Future Slices (to be added when created)**:
   - Packaging manifests (Windows MSIX/winget, macOS `Info.plist`, Linux `.desktop` / AppStream / Flathub manifest, Android `AndroidManifest.xml` / Gradle `applicationId`).
   - SQLite database filename / OS standard data directory identifier.
