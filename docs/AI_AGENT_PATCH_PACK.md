# Aurora Player — Blueprint Patch Pack

Apply this pack to `docs/AI_AGENT_SLICES.md`. It assumes the file currently has 162 slices (001–162) in 14 phases plus an Appendix A. Do not renumber any existing slice. Every change below is additive or a replacement of one block.

---

## Patch 1 — Insert Part 3A after Part 3

Find the heading that starts `# Part 4` (or the first `# Part 4` line). Insert the following section immediately **before** it, so it sits after Part 3.

````text
# Part 3A — Standing rules and environment (paste ONCE with Part 3)

Environment facts (verified in Phases 0-2; do not re-probe unless a slice says so):
- Windows host C:\Users\Administrator\Desktop\Gem Media player; MSYS2 UCRT64 (GCC 16.2.0, CMake 4.5.1, Ninja 1.13.2, Catch2 3.x); Qt 6.12.1; mpv 0.42.0-2 (client API 2.6); ffmpeg 9.1-2; clang-format 23.1.6.
- OpenGL 4.6 works only with QT_QPA_PLATFORM=windows in an interactive session; offscreen has no OpenGL. MinGW cannot run sanitizers. WSL and Docker are not installed. The GitHub repo is private: the agent cannot read CI logs; the user confirms CI.
- GitHub Actions on ubuntu-24.04 (GCC 13.3): Qt 6.12.1 via aqtinstall 3.3.0; libplacebo v7.387.0 and mpv v0.42.0 built from pinned source (no Lua, so no ytdl option). Jobs: Policy/Pins/Format; Build/CTest/Lint; ASan+UBSan; TSan; Required CI Gate.

Rules:
1. 60-second timeout on every command; long builds run in the background and are polled.
2. Mock-first tests unless the slice needs real media/Qt; real-media and windowed checks go through the headless harness or are labeled needs-hw;interactive-session-only.
3. Report CTest counts before and after and confirm each new test is in the build.
4. Before pushing run ALL local checks: full ctest, boundary check, QML lint (tools/scripts/lint.ps1 -QmlOnly), format check, actionlint, check-pins, verify-action-pins.
5. After pushing, wait for the user to confirm the GitHub run is green before the next slice; never mark a CI item MET without the log.
6. Never use version numbers, hashes, or API names from memory; show the command output that proves them.
7. Do not weaken tests, warnings, lint rules, or sanitizer suppressions.
8. Report each acceptance item as MET / NOT MET / BLOCKED with evidence and show git status after pushing.
9. The repo's real directory layout is authoritative over the blueprint's paths.
````

---

## Patch 2 — Replace the entire Slice 046 block

Find the block starting `### Slice 046 —` and ending immediately before `### Slice 047 —`. Replace that whole block with this:

````text
EXECUTE SLICE 046 — Design tokens & themes   [Phase 3 | Needs: 045, orientation bug fixed, CI green]
KNOWN ENVIRONMENT (do not re-probe): Windows host, Qt 6.12.1 (MSYS2 UCRT64); GitHub Actions Ubuntu 24.04 headless (QT_QPA_PLATFORM=offscreen, qmllint from pinned Qt 6.12.1 with -I build/<preset>/apps/desktop, .qmllint.ini MaxWarnings=0). Existing directory layout (QML lives in src/ui/qml; put theme files in a `theme/` subfolder there). Do not use Qt API names from memory: verify in the installed Qt 6.12 docs/headers how to detect the system color scheme and whether any supported API reports a reduced-motion preference. If no supported reduced-motion API exists, implement the app setting only and document system detection as unsupported/untested. 60-second timeout per command. State CTest counts before and after and confirm each new test is in the build.
GOAL: Every visual value in the UI comes from tokens; Light, Dark and High-Contrast themes work and are contrast-checked.
INSTRUCTIONS:
1. Single source of truth: keep the palette and scale values in ONE data file consumed both by the QML `Theme` singleton and by the contrast checker, so the check tests the real values and no hex values are duplicated in QML. Choose and justify the mechanism (for example a C++ QObject that parses the file and exposes tokens, or a CMake-generated singleton). It must register correctly in the Aurora.Ui module, work under qmllint exactly as CI runs it, and work offscreen.
2. Define tokens: color roles (surface, surfaceVariant, onSurface, accent, onAccent, danger, overlayScrim, focusRing, disabled), spacing scale, radii, elevation, typography scale (sizes, weights, one font-family fallback list; do not bundle font files), icon sizes, motion durations and easings, and a minimum interactive target size. Make accent color and UI density (a spacing/size multiplier) first-class tokens that a theme can override, not constants; later slices will add user theme files that only override token values (data only, no QML).
3. Provide three palettes (Light, Dark, High-Contrast) and a contrast checker (tools/scripts/check-contrast.py, Python standard library only so it runs on Windows MSYS2 and Linux CI). It computes WCAG ratios for a declared list of text/background and UI-component pairs and fails for less than 4.5:1 text or less than 3:1 UI components. Wire it into CTest and into the CI policy job. Show it FAILING on a deliberately bad palette entry and passing after you revert.
4. Theme selection: System / Light / Dark / High contrast. System follows the OS (use the verified Qt 6.12 API). The user's choice is stored through ISettingsStore in the settings model's UI category (add the field with validation, a default, and a migration test), and a change applies live without restart. Test the settings validation mock-first (no real window), and test the QML property switching with a headless offscreen test.
5. Motion: add a reduced-motion setting and a `motion.reduced` token that zeroes or shortens durations. Use system detection only if the verification described in the KNOWN ENVIRONMENT note found a supported API; otherwise label it unsupported.
6. Token-usage lint (tools/scripts/lint-qml-tokens.py, standard library only, runs in the CI policy job): flag hard-coded colors (#hex and named colors), literal pixel font sizes, and literal spacing/radius numbers in src/ui/qml outside the theme folder, with a short documented allow-list. Prove it catches a planted violation. Convert the existing QML (Main.qml, PlayerScreen.qml, LibraryScreen.qml, SettingsScreen.qml) to tokens so the lint passes.
7. Keep qmllint at 0 warnings exactly as CI runs it (pragma ComponentBehavior: Bound where needed), run the local pre-push checklist, make sure the player still starts and plays (tools/scripts/e2e-smoke.ps1), and document the tokens and how to add one in docs/architecture/DESIGN_TOKENS.md.
NOT IN SCOPE: component library (Slice 047), layouts (Slice 048), icons or fonts, final visual identity, animations beyond the tokens.
ACCEPTANCE:
- [ ] One source of truth for token values; no duplicated color values in QML.
- [ ] Contrast check passes for all three themes in CI; it fails on a planted bad value.
- [ ] Theme choice persists via settings with validation and a migration test, and applies live.
- [ ] Reduced-motion token works from the app setting; system detection is verified or labeled unsupported.
- [ ] Token lint passes on all QML and catches a planted violation.
- [ ] qmllint reports 0 warnings (CI invocation); e2e-smoke and full ctest pass; push done and CI green (I will confirm).
VERIFY: `python tools/scripts/check-contrast.py`; `python tools/scripts/lint-qml-tokens.py`; `tools/scripts/lint.ps1 -QmlOnly -BuildDir build/dev-debug`; `ctest --preset dev-debug --output-on-failure`
COMMIT: feat(ui): add design tokens and themes
````

---

## Patch 3 — Inject SETUP NOTE lines into every slice from 047 to 179

Rule: immediately after each block's first line (`EXECUTE SLICE NNN — ...`), insert exactly ONE plain paragraph (no number, no heading) carrying the note below. It must not count as an instruction; instruction counts must stay 4–8. For a slice listed with two notes, insert two paragraphs in the order given.

### Note texts

**UI**
`SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.`

**LOGIC**
`SETUP NOTE (LOGIC): Mock-first — unit tests use MockEngine, ManualDispatcher and the test clock; no real mpv, no real media, no sleeps. Anything needing real media/Qt goes through the PlaybackScenario headless harness or is labeled needs-hw;interactive-session-only. Standing rules (Part 3A) apply.`

**LOGIC/FS (for 079 and 080 only)**
`SETUP NOTE (LOGIC/FS): Mock-first. Use temp directories and local sockets/pipes in tests; abstract Windows named pipes vs POSIX sockets behind one interface. Standing rules (Part 3A) apply.`

**ANDROID**
`SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply.`

**WINDOWS**
`SETUP NOTE (WINDOWS): Windows packaging is tested on this PC and, if available, in a clean VM; verify the deployment tool name in the installed Qt (windeployqt) rather than assuming it. Code signing needs certificates that do not exist yet: dry-run with throwaway test certificates only, never real secrets. Standing rules (Part 3A) apply.`

**MACOS**
`SETUP NOTE (MACOS): No Mac is available here. macOS builds can only be validated on a GitHub macOS runner; Gatekeeper, notarization and security-scoped bookmark behavior are BLOCKED until Mac access exists. Do not mark macOS items MET from another OS. Standing rules (Part 3A) apply.`

**LINUX**
`SETUP NOTE (LINUX): Linux packaging is validated in CI containers only; WSL and Docker are not installed on this PC. Desktop-environment checks (X11/Wayland/portals/file associations) are BLOCKED/untested unless the user runs them and supplies results. Standing rules (Part 3A) apply.`

**PLATFORM**
`SETUP NOTE (PLATFORM): Per-OS adapters behind interfaces. Windows behavior is tested here; Linux is built in CI with fakes; macOS is untested or BLOCKED. Never mark an item MET from a different OS. Credential Manager (109) is testable on Windows; Secret Service/Keychain are untested. Standing rules (Part 3A) apply.`

**CATALOG**
`SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.`

**ENGINE**
`SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.`

**NETWORK**
`SETUP NOTE (NETWORK): All tests run against a local controlled server; no internet or third-party services in tests. Threat model, consent, and off-by-default come before enabling any network feature. No credentials in logs. Verify which protocols the Windows mpv and the Linux CI mpv were built with — they differ. Standing rules (Part 3A) apply.`

**PLUGIN**
`SETUP NOTE (PLUGIN): Do not start until Phases 1-7 are done and the threat model (Slice 129) is drafted. Choose the runtime by ADR with pinned versions and licenses. Plugins are off by default. Hostile sample plugins are mandatory tests. Standing rules (Part 3A) apply.`

**RUST**
`SETUP NOTE (RUST): An ADR with profiling/safety evidence must justify this phase before starting. Check the Rust toolchain here and on CI (pin via rust-toolchain.toml). If not justified, skip the phase and record it in HANDOFF.md. Standing rules (Part 3A) apply.`

**SECURITY**
`SETUP NOTE (SECURITY): Reuse existing scanners and validators (hand-written Redaction scanner, central validators, boundary/pin checks); do not add a second engine for the same job. libFuzzer needs Clang and runs in Linux CI; MinGW cannot run it. Standing rules (Part 3A) apply.`

**PERF**
`SETUP NOTE (PERF): Benchmarks run on this PC with the hardware recorded; shared CI runners are never a performance gate. Use the Qt Quick profiler for UI work. Android measurements are BLOCKED until a device exists. Soak runs go overnight on this PC with user approval; CI runs a short seeded version. Standing rules (Part 3A) apply.`

**RELEASE**
`SETUP NOTE (RELEASE): No certificates or accounts exist. Dry-run signing with throwaway test certificates only; never request or store secrets in the repo or chat. Items needing user accounts (Authenticode, Apple Developer ID, Play signing) are BLOCKED until provided via CI secrets. Slice 157 also needs the license decision (003), the name/trademark check (002), and an LGPL/GPL audit of the actual mpv/ffmpeg binaries shipped (MSYS2 builds may carry GPL components; verify). Standing rules (Part 3A) apply.`

**POST-MVP**
`SETUP NOTE (POST-MVP): Documentation/process slice; no code unless stated. Standing rules (Part 3A) apply.`

### Note mapping

| Slice(s) | Note(s) to insert |
|---|---|
| 047–057 | UI. For 054 add: ` Display scale and multi-monitor checks are manual: write docs/qa/DISPLAY_MATRIX.md as a checklist the user fills in; only this PC's displays can be verified.` For 055 add: ` Real screen-reader testing (Narrator/NVDA) cannot be done by the agent: write docs/qa/A11Y_AUDIT_1.md and mark screen-reader items BLOCKED until the user supplies results.` |
| 058, 059 | LOGIC |
| 060, 061 | UI |
| 062–072 | ANDROID. For 063 add: ` This slice is a go/no-go ADR: decide with evidence and record it.` |
| 073, 074 | WINDOWS |
| 075, 076 | MACOS |
| 077, 078 | LINUX |
| 079, 080 | LOGIC/FS |
| 081–083 | PLATFORM |
| 084–095 | CATALOG |
| 096–107 | ENGINE |
| 108 | ENGINE, then NETWORK |
| 109 | PLATFORM |
| 110–116 | NETWORK |
| 117 | NETWORK, then UI |
| 118–123 | PLUGIN |
| 124–128 | RUST |
| 129–135 | SECURITY |
| 136–141 | PERF |
| 142 | SECURITY |
| 143–145 | UI. For 143 add: ` Verify lupdate/lrelease availability in the installed Qt (MSYS2) and in the CI aqt install; do not assume tool names.` |
| 146 | POST-MVP |
| 147–149 | UI |
| 150–157 | RELEASE |
| 158–162 | POST-MVP |
| 163 | ENGINE |
| 164 | UI |
| 165–167 | ENGINE |
| 168 | UI |
| 169–171 | CATALOG |
| 172 | PLATFORM |
| 173 | NETWORK |
| 174 | UI |
| 175 | ENGINE |
| 176 | UI |
| 177, 178 | ENGINE |
| 179 | POST-MVP |

---

## Patch 4 — Instruction appends (merge into the stated instruction; do not add a new numbered instruction)

- **Slice 049, instruction 1** — append: `Add a custom speed entry (validated 0.25–4.0, same bounds as the service), configurable skip-forward/back intervals (setting, default 10 s, validated range), and an exact-vs-fast (keyframe) seek toggle exposed through the existing seek request.`
- **Slice 057, instruction 1** — append: `Include: skip intervals, default seek mode, stream cache size/duration limits (validated, applied through the engine only where the capability exists), and per-file memory toggles once Slice 169 exists (hide until then).`
- **Slice 096, instruction 1** — append: `Wire live chapter-list node parsing into the mpv event path first (it was deferred from Slice 044; add it to the observed-property table and the mapper tests, as was done for track-list).`
- **Slice 097, instruction 2** — append: `Support an optional short text note per bookmark (length-capped, Unicode-safe, shown in the list and tooltip, included in export/import).`
- **Slice 099, instruction 2** — append: `Add channel balance (left/right) and a night-mode dynamic range compression option (verify the supported filter in the pinned mpv/ffmpeg; label its tradeoffs). Volume boost above 100% (Slice 037 soft-boost) must require the limiter to be enabled and show the clipping warning.`
- **Slice 112, instruction 2** — append: `Enable RTSP natively only if the pinned engine build supports it and it passes a local test stream; keep it off by default behind a setting with a confirmation (plugins are not a protocol mechanism).`
- **Slice 133, instruction 1** — append: `Most of this already exists from Phase 2: asan/tsan presets and Linux CI jobs, tracked suppression files. Audit what exists, then add only what is missing (MSVC ASan if a Windows runner is used, macOS only if a runner is used, the nightly extended job).`
- **Slice 134, instruction 1** — append: `Audit first: warnings-as-errors, clang-tidy (lint.sh), qmllint (0 warnings), the boundary checker, pin checks and action-pin verification already run in CI; add only the missing analyzers (cppcheck or CodeQL, gitleaks, REUSE/SPDX) and document what runs where.`

---

## Patch 5 — Append the addendum (Slices 163–179) immediately before Appendix A

Insert the whole of Part 6 below directly before the line that starts `# Appendix A`.

# Part 6 — Addendum slices (163–179): features added after the first playable milestone

These 17 slices cover features requested after the original 162 were written. **Numbers are append-only so nothing is renumbered**; each slice says where in the execution order it belongs (**Insert after**). Run it at that point, not at the end. The standing rules in Part 3A apply to every slice.

| Slice | Feature | Insert after | Needs |
|---|---|---|---|
| 163 | Video geometry: aspect modes, rotate/flip, zoom/pan/crop | 100 | 043, 061, 100 |
| 164 | Desktop window modes: borderless, always-on-top, mini-player | 054 | 053, 054 |
| 165 | Audio output: channel downmix, passthrough | 081 | 037, 081 |
| 166 | Screenshot / frame export | 107 | 043, 107 |
| 167 | Seek-preview thumbnail generator and cache | 091 | 044, 091 |
| 168 | Seek-preview popup and chapter thumbnails | 096 | 049, 096, 167 |
| 169 | Per-file memory (speed, volume, tracks, delays, geometry) | 092 | 038, 040, 092 |
| 170 | Shows grouping, per-show preferences, next-episode autoplay | 094 | 093, 094, 169 |
| 171 | Collections, tags, favorites | 093 | 085, 093 |
| 172 | Portable mode | 073 | 025, 073 |
| 173 | Custom URI scheme (aurora://), opt-in | 131 | 079, 080, 108, 131 |
| 174 | Sleep timer and end-of-playback actions | 083 | 037, 083 |
| 175 | Audio-only mode | 098 | 038, 048 |
| 176 | User themes (data-only), accent color, density | 057 | 046, 057 |
| 177 | Render quality profiles | 102 | 042, 102 |
| 178 | Stream quality selection (HLS/DASH variants) | 112 | 107, 112 |
| 179 | Multiple windows: design record only | 162 | 080, 157 |

### Slice 163 — Video geometry: aspect, rotate/flip, zoom/pan/crop

````text
EXECUTE SLICE 163 — Video geometry   [Addendum | Needs: 043, 061, 100 | Insert after: 100]
GOAL: Aspect-ratio modes, rotation/flip, and zoom/pan/crop through one validated model, with capability-gated UI.
INSTRUCTIONS:
1. Define a pure domain `VideoGeometry` model: aspect mode (Original, Fit, Fill, Stretch, Crop, 16:9, 4:3, Custom ratio), rotation (0/90/180/270), flipH, flipV, zoom (bounded), pan offsets (bounded), and an optional crop rectangle; validators reject NaN, infinity, negative sizes, and out-of-range values with typed errors, and reset restores defaults.
2. Map the model to engine properties only inside src/playback/mpv. Look up each property/filter name for aspect override, rotation, flips, zoom, pan, and crop in the installed mpv 0.42 documentation or `mpv --list-properties` output and show the evidence; flips and crop may need a video filter, and the Linux CI build of mpv may differ from Windows, so set a capability flag per feature instead of assuming.
3. The video was recently found rendering upside down because of a render-path flip. Make sure user flips and rotation compose correctly with that fix: add a generated asymmetric test pattern fixture (distinct corners) and an orientation check for each flip/rotation combination (needs-hw;interactive-session-only for the on-screen part, a headless property round-trip for the rest).
4. Expose set/reset geometry on the service and view model with echo suppression (same pattern as Slice 037), and add the aspect/rotate/zoom entries to the existing context menu from Slice 061 (QML, theme tokens only, qmllint 0 warnings); unsupported options are disabled with an explanation, never faked.
5. Define limits and API for later users: pan is clamped so the video can never leave the viewport entirely, zoom has documented min/max, and the API is what Android pinch-zoom (Slice 068) will call; do not implement gestures here.
6. Tests: validator and composition unit tests (mock-first), a headless scenario on real mpv proving the properties are applied and read back, and the orientation checks from step 3.
NOT IN SCOPE: gestures, per-file persistence (Slice 169), render quality (Slice 177).
ACCEPTANCE:
- [ ] All geometry values validate; invalid input is rejected with typed errors.
- [ ] Properties are applied on real mpv (headless scenario) and unsupported ones are capability-disabled.
- [ ] Flip/rotate combinations render with the correct orientation (evidence from the asymmetric pattern).
- [ ] qmllint 0 warnings; CTest counts before/after stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R geometry --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(playback): add video geometry controls
````

### Slice 164 — Desktop window modes: borderless, always-on-top, mini-player

````text
EXECUTE SLICE 164 — Desktop window modes   [Addendum | Needs: 053, 054 | Insert after: 054]
GOAL: Borderless, always-on-top, and a small mini-player window, without breaking rendering or playback.
INSTRUCTIONS:
1. Add a window-mode model (normal, borderless, always-on-top flag, mini-player) to the settings/UI state with validated, persisted geometry per mode (reuse the geometry validation from Slice 054) and defaults that keep the current behavior.
2. Implement the modes through Qt window flags; verify in the Qt 6.12 documentation which flags exist and which platform limits apply (for example always-on-top is not reliable on Wayland) and record that in a platform table instead of promising it everywhere.
3. Changing flags can recreate the native window: prove with the render resource counters from Slice 043 that the render context is either preserved or recreated cleanly, and that playback resumes at the same position (headless counter test with the fake renderer, windowed check needs-hw;interactive-session-only).
4. Build the mini-player as the desktop picture-in-picture equivalent (small, minimal chrome, overlay controls, remembers its own geometry) and document that it is not an OS-native PiP window.
5. Register the actions in the Action registry with default shortcuts, menu entries, and accessible names; everything must work by keyboard alone, and tokens-only QML with qmllint 0 warnings.
6. Tests: settings validation and state logic headless (also on Linux CI), windowed behavior needs-hw, and a docs/architecture/WINDOWING.md listing Windows (tested here), Linux and macOS (untested unless proven in CI).
NOT IN SCOPE: Android PiP (Slice 070), multiple windows (Slice 179), native macOS PiP.
ACCEPTANCE:
- [ ] Each mode can be entered and left by mouse and keyboard, and geometry is restored.
- [ ] Render counters show no leak and playback position is preserved across mode changes.
- [ ] Platform limits are documented honestly; untested platforms are labeled.
- [ ] qmllint 0 warnings; CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R window_modes --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(ui): add desktop window modes and mini-player
````

### Slice 165 — Audio output: channel downmix and passthrough

````text
EXECUTE SLICE 165 — Audio downmix & passthrough   [Addendum | Needs: 037, 081 | Insert after: 081]
GOAL: Stereo downmix and opt-in passthrough with explicit rules for what each disables.
INSTRUCTIONS:
1. Define `AudioOutputConfig` (target channel layout: Auto/Stereo/other layouts the engine supports, downmix normalize on/off, passthrough formats opt-in list) with validation and conservative defaults (passthrough off); look up the mpv 0.42 option names in the installed documentation and show the evidence.
2. Write the interaction table in code and docs: passthrough versus equalizer (Slice 099), loudness (Slice 105), volume boost, speed other than 1.0, and software volume; the service must disable the conflicting feature with a visible notice, never silently.
3. Combine with device selection (Slice 081): passthrough is only attempted when the user enables it, and a failure (device refuses, format unsupported) falls back to decoded PCM with a non-modal notice; add a fault-injection test for the fallback path.
4. Expose the config through the service and view model with capability gating and persistence, and show clear labels that passthrough bypasses volume control.
5. Tests: mock-first validation and interaction-table tests; a headless real-mpv scenario that downmixes a generated 5.1 fixture to stereo and verifies the property and output channel count where the engine reports it; passthrough cannot run headless.
6. Passthrough needs real hardware (an AV receiver or HDMI device): write docs/qa/AUDIO_PASSTHROUGH.md as a checklist the user runs, and mark that acceptance item BLOCKED until the user supplies the results.
NOT IN SCOPE: spatial audio, per-device EQ profiles, Android audio routing.
ACCEPTANCE:
- [ ] Downmix applies and is verified on a 5.1 fixture; invalid config is rejected.
- [ ] Interaction table is implemented and tested; conflicts produce notices.
- [ ] Passthrough fallback to PCM is tested via fault injection; real passthrough is BLOCKED pending user hardware results.
- [ ] CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R audio_output --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(playback): add audio downmix and passthrough controls
````

### Slice 166 — Screenshot and frame export

````text
EXECUTE SLICE 166 — Frame export   [Addendum | Needs: 043, 107 | Insert after: 107]
GOAL: Save the current frame as PNG or JPEG, safely and without blocking the UI.
INSTRUCTIONS:
1. Define `IFrameExporter` in the app layer and implement it in the mpv adapter; verify the mpv 0.42 screenshot command names and modes (video only, with subtitles, window) in the installed documentation and show the evidence; set a capability flag when unavailable.
2. Support PNG and JPEG with a validated JPEG quality setting, an option to include or exclude subtitles, and the current playback position stored in the result for the notification.
3. Output location comes from a user-chosen folder through the existing file-picker abstraction or a validated default; build the file name from a sanitized title plus timestamp, reject traversal and reserved names, define the overwrite policy, and never log the full path.
4. Run the export asynchronously with typed errors for permission, disk-full, and engine failures; on Android the destination must use scoped storage (SAF/MediaStore), which is documented and marked BLOCKED until device testing.
5. Add the shortcut and menu entry through the Action registry and a non-blocking confirmation with an "open folder" action that goes through a platform abstraction (no shell strings).
6. Tests: filename sanitization property tests, a fake exporter for the service and UI, and a headless real-mpv scenario that exports a frame of a generated fixture and checks image size and a few pixels.
NOT IN SCOPE: video clip export, GIF, batch export, editing.
ACCEPTANCE:
- [ ] PNG and JPEG frames are written correctly (verified on a fixture); subtitle option works.
- [ ] Hostile file names and paths are rejected; no raw paths in logs.
- [ ] Failures are typed and non-modal; Android destination is documented and BLOCKED.
- [ ] CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R frame_export --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(playback): add screenshot and frame export
````

### Slice 167 — Seek-preview thumbnail generator and cache

````text
EXECUTE SLICE 167 — Preview thumbnail generator   [Addendum | Needs: 044, 091 | Insert after: 091]
GOAL: Fast, bounded, cancelable preview thumbnails for scrubbing, without disturbing playback.
INSTRUCTIONS:
1. Decide how to decode preview frames by measurement, not preference: compare a second headless mpv handle with screenshot-raw seeking against an ffmpeg-based extraction worker on the generated fixtures (latency per thumbnail, CPU, memory), record the numbers in an ADR, and keep the main playback engine untouched.
2. Define `IThumbnailProvider` (request media id, timestamp, size; async result; cancelable) with coalescing so a fast scrub only decodes the latest request, bounded concurrency (1 or 2 workers), and per-request timeouts.
3. Reuse the Slice 091 cache infrastructure for a bounded memory LRU plus an optional disk cache (content-addressed key = file fingerprint + time bucket + size), with eviction, invalidation on file change, and a privacy setting that disables the disk cache.
4. Choose a time-bucket strategy (thumbnails every N seconds scaled by duration) with lazy generation on hover and optional background pre-generation only while idle; everything stops when the app is inactive, minimized, or the feature is disabled (Slice 140 policy); network streams are excluded by default.
5. Treat media as untrusted: decode in the worker with timeouts and memory caps, cache failures negatively with expiry, and never let a decoder crash take down the app.
6. Tests: mock provider tests for cancellation, coalescing and eviction (also on Linux CI), a headless real-media test that extracts correct frames from fixtures with a pixel check, and a bounded-memory test; clean up temp files.
NOT IN SCOPE: the popup UI (Slice 168), library thumbnails (Slice 091 already covers them), online artwork.
ACCEPTANCE:
- [ ] The ADR records measured numbers for both options and the chosen one.
- [ ] Rapid scrubbing results in canceled or coalesced requests, never a backlog.
- [ ] Memory and disk caches stay under their configured limits; disabling the setting writes nothing.
- [ ] CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R preview_thumbs --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(catalog): add bounded preview thumbnail provider
````

### Slice 168 — Seek-preview popup and chapter thumbnails

````text
EXECUTE SLICE 168 — Seek preview UI   [Addendum | Needs: 049, 096, 167 | Insert after: 096]
GOAL: A thumbnail popup above the timeline while hovering or scrubbing, plus thumbnails in the chapter list.
INSTRUCTIONS:
1. Build a SeekPreview QML component that shows a thumbnail, the timestamp, and the chapter title above the pointer position on the scrubber; it clamps inside the window at the edges, mirrors correctly in RTL, and uses theme tokens only.
2. Wire hover and drag in the scrubber (Slice 049) through the view model, not the engine: debounce the requests, show a placeholder while loading, and fall back to a timestamp-only preview when thumbnails are disabled or unavailable.
3. Show per-chapter thumbnails in the chapter list panel (Slice 096) using the same provider and the same cache.
4. Accessibility: the preview is visual only; keyboard seeking announces the timestamp and chapter through the existing accessible mechanism without announcing on every hover event, and reduced-motion settings are honored.
5. Add the settings (enabled, size, disabled by default for network streams) and make sure privacy settings are respected.
6. Tests: view-model logic and edge clamping headless offscreen (also on Linux CI), qmllint 0 warnings, and a windowed visual check labeled needs-hw;interactive-session-only.
NOT IN SCOPE: thumbnail generation (Slice 167), storyboard formats from streaming services.
ACCEPTANCE:
- [ ] The popup follows the pointer, never overflows the window, and degrades to a timestamp when no thumbnail exists.
- [ ] Chapter thumbnails appear in the list; disabled mode shows none and generates none.
- [ ] qmllint 0 warnings; token lint passes; CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R seek_preview --output-on-failure`; `tools/scripts/lint.ps1 -QmlOnly -BuildDir build/dev-debug`
COMMIT: feat(ui): add seek preview popup and chapter thumbnails
````

### Slice 169 — Per-file memory

````text
EXECUTE SLICE 169 — Per-file playback memory   [Addendum | Needs: 038, 040, 092 | Insert after: 092]
GOAL: Remember speed, volume, tracks, delays, and geometry per file, only when the user wants it.
INSTRUCTIONS:
1. Define a `PlaybackPreferences` domain type per media item (speed, volume, audio and subtitle choice, subtitle/audio delay, aspect/geometry when Slice 163 exists), each field opt-in through settings ("remember per file"), stored sparsely (only values that differ from defaults).
2. Store the preferences in the catalog (schema migration with a test) keyed by item identity/fingerprint with a locator fallback; nothing is stored when history is off, and the data is included in export/import (Slice 095).
3. Document and test the precedence order: defaults, then show/folder preferences (Slice 170), then per-file preferences; apply them after the track list is known and reapply on TracksChanged.
4. Remember tracks by language, title, and index heuristics, never by raw stream id, so a file with reordered tracks does not select the wrong one; add tests with stale-id cases.
5. Save on stop, end, and background with throttling, flush on shutdown, and provide clear controls (per item, per folder, all) wired to the Privacy settings page.
6. Tests: mock-first precedence and matching tests, history-off writes nothing, migration test from the previous schema, and a headless real-mpv scenario that reopens a fixture and sees the saved speed, volume, and subtitle track applied.
NOT IN SCOPE: show-level logic (Slice 170), cross-device sync.
ACCEPTANCE:
- [ ] Saved preferences apply on reopen in the documented precedence order.
- [ ] Reordered or missing tracks never apply a wrong selection.
- [ ] History off means no preference rows are written; clear controls delete them.
- [ ] CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R per_file_prefs --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(catalog): add per-file playback preference memory
````

### Slice 170 — Shows, per-show preferences, next-episode autoplay

````text
EXECUTE SLICE 170 — Shows and autoplay   [Addendum | Needs: 093, 094, 169 | Insert after: 094]
GOAL: Group episodes into shows, apply show-level preferences, and continue to the next episode predictably.
INSTRUCTIONS:
1. Group by folder by default, with optional filename parsing (SxxExx, 1x02, and similar) behind a setting; the parser is a pure, bounded function (no catastrophic backtracking) tested with Unicode, adversarial, and very long names.
2. Store show-level preferences using the same fields as Slice 169 at show scope with lower precedence than per-file; users can override the grouping by merging or splitting shows, stored in the catalog with a migration test.
3. Implement next-episode autoplay with numeric-aware natural ordering and a setting (off, ask, auto); when the queue ends, show a cancelable countdown overlay and honor repeat modes and the history-off setting.
4. Handle gaps, specials, multi-part files, and duplicates with documented rules, and show a "continue watching" row in the library using the watch state from Slice 092 without extra per-row queries.
5. The autoplay logic is a state machine driven by the test clock; the overlay is token-only QML with qmllint 0 warnings.
6. Tests: parser corpus, ordering, autoplay state machine, precedence with Slice 169, and history-off behavior, all mock-first.
NOT IN SCOPE: online metadata or poster lookup, subtitle downloading, cross-device sync.
ACCEPTANCE:
- [ ] Episodes group and order correctly on the test corpus, including hostile names.
- [ ] Autoplay moves to the next episode per the setting and can be canceled.
- [ ] Show-level preferences apply below per-file preferences.
- [ ] qmllint 0 warnings; CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R shows --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(catalog): add show grouping and next-episode autoplay
````

### Slice 171 — Collections, tags, and favorites

````text
EXECUTE SLICE 171 — Collections, tags, favorites   [Addendum | Needs: 085, 093 | Insert after: 093]
GOAL: Let users organize media with favorites, tags, and manual collections.
INSTRUCTIONS:
1. Add a schema migration (with a migration test from the previous schema) for favorites, tags, and collections, and repository interfaces in domain terms with the SQLite implementation only in src/catalog.
2. Tags are free text with length caps, Unicode normalization, and case-insensitive uniqueness; favorites are a toggle; decide in an ADR whether manual collections are separate from playlists or a playlist flag, and document the difference for users.
3. Add the UI to filter by tag, favorite, and collection, with bulk tagging and full keyboard and screen-reader operation (tokens-only QML, qmllint 0 warnings).
4. Integrate with search (Slice 093): tags are searchable or filterable using parameterized SQL only, and `EXPLAIN QUERY PLAN` shows the indexes are used.
5. Include the new data in export/import (Slice 095) with the same validation limits, and make "delete all library data" remove it.
6. Tests: migration, constraints, search, bulk operations, hostile tag strings, and a 100k-item performance check recorded in the PR.
NOT IN SCOPE: smart/auto collections, sharing collections, cloud sync.
ACCEPTANCE:
- [ ] Favorites, tags, and collections persist, filter, and search correctly.
- [ ] Migration and export/import round trips pass; hostile input is rejected or normalized.
- [ ] Index use is shown with query plans; qmllint 0 warnings; CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R tags --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(catalog): add favorites, tags, and collections
````

### Slice 172 — Portable mode

````text
EXECUTE SLICE 172 — Portable mode   [Addendum | Needs: 025, 073 | Insert after: 073]
GOAL: A portable build keeps all data next to the executable and never touches the system.
INSTRUCTIONS:
1. Define portable mode as a marker file next to the executable or a `--portable` command-line option, and resolve every data location (settings, database, caches, logs, themes) through IPlatformInfo so no module hardcodes a path; add a test that fails if any module resolves a path another way.
2. In portable mode all data lives under a `data` folder next to the executable; check write permission at start and report a clear error for read-only locations (for example a locked USB stick) instead of silently falling back to the user profile.
3. Handle removable media: library roots store a root id plus relative paths so a changed drive letter does not break the library, with documented behavior when a root is missing.
4. Portable mode must not write to the registry or register file associations or URL schemes; keep the installer build and the portable zip clearly separated in the packaging output.
5. Tests: path-resolver unit tests on temp directories, a "no writes outside the data folder" test with a fake file system or a file-write recorder, and a clean-folder run on this PC.
6. Write docs/user/PORTABLE.md with how to create, move, back up, and delete a portable copy.
NOT IN SCOPE: automatic migration between installed and portable modes beyond the existing export/import.
ACCEPTANCE:
- [ ] A portable run writes only inside its data folder (evidence from the test).
- [ ] Read-only and missing-drive cases give clear errors.
- [ ] No registry or association changes occur in portable mode.
- [ ] CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R portable --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(platform): add portable mode
````

### Slice 173 — Custom URI scheme (aurora://), opt-in

````text
EXECUTE SLICE 173 — aurora:// URI scheme   [Addendum | Needs: 079, 080, 108, 131 | Insert after: 131]
GOAL: Open an https stream from a link, safely, only if the user enabled it.
INSTRUCTIONS:
1. Write the threat-model entry first (docs/security): any web page can trigger the scheme, so define the only allowed action (open an https URL), forbid local paths, extra arguments, and commands, and require a confirmation dialog showing the full host, with lookalike-character warnings from the central validators.
2. Parse `aurora://open?url=<https-url>` strictly: length caps, a single percent-decoding pass, no embedded credentials, no control characters, and the same scheme allow-list and network-confirmation policy as Slice 108; reuse the validators from Slice 131 rather than writing new ones.
3. Register the scheme per platform only when the setting is on (the setting is off by default): Windows under the current user when installed (never in portable mode), the macOS URL type in the bundle, and the Linux desktop entry handler; unregister when the setting is turned off or on uninstall.
4. Route accepted links through the single-instance forwarding (Slice 080) into the normal open flow, never directly to the engine.
5. Tests: a hostile-input corpus (encoded traversal, embedded credentials, huge URLs, nested schemes), a fuzz target seed (Slice 132), the confirmation flow headless, and a registration test with a fake registry/file system.
NOT IN SCOPE: deep links into the library, authentication, accepting file: or other schemes.
ACCEPTANCE:
- [ ] Only well-formed https links reach the confirmation dialog; everything else is rejected with a typed error.
- [ ] The scheme is not registered unless the user enables it, and unregistering works.
- [ ] No link can open a local file or pass engine options.
- [ ] CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R uri_scheme --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(platform): add opt-in aurora URI scheme handler
````

### Slice 174 — Sleep timer and end-of-playback actions

````text
EXECUTE SLICE 174 — Sleep timer   [Addendum | Needs: 037, 083 | Insert after: 083]
GOAL: Stop playback after a time or at the end of an item or queue, with a gentle fade and safe actions.
INSTRUCTIONS:
1. Model the sleep timer as a pure state machine over IClock: off, after N minutes, end of the current item, end of the queue, or after N items; the action is stop, pause, or quit the app, and the timer is not persisted across restarts.
2. Add a configurable fade-out over the last seconds using the service volume API with echo suppression, and restore the previous volume afterwards; fade progress is driven by the clock so tests need no sleeps.
3. Computer sleep, hibernate, and shutdown are optional extras behind a separate setting that is off by default, executed only through OS APIs behind an `IPowerActions` interface per platform (never a shell command), with a visible cancelable countdown before acting.
4. Add the timer menu and a visible countdown with accessible names and keyboard access (tokens-only QML, qmllint 0 warnings); the timer keeps working while the window is minimized.
5. On Android the action goes through the foreground service and media session from Slice 067 and is BLOCKED for acceptance until tested on a device.
6. Tests: state machine and fade ramp with the test clock, cancellation, a fake `IPowerActions`, and a check that the power actions are never invoked unless the extra setting is on.
NOT IN SCOPE: scheduled playback, alarms, wake-up timers.
ACCEPTANCE:
- [ ] Each timer mode ends playback at the right moment (test clock evidence) and the volume is restored afterwards.
- [ ] Computer sleep or shutdown cannot happen unless the user enabled it and let the countdown finish.
- [ ] qmllint 0 warnings; CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R sleep_timer --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(app): add sleep timer and end-of-playback actions
````

### Slice 175 — Audio-only mode

````text
EXECUTE SLICE 175 — Audio-only mode   [Addendum | Needs: 038, 048 | Insert after: 098]
GOAL: Play only the audio of any file, saving CPU and power, and switch back without losing the position.
INSTRUCTIONS:
1. Add an `audioOnly` state to the service: video decoding is turned off through the engine (look up the correct mpv 0.42 property for disabling the video track in the installed documentation and show the evidence) and the video surface is hidden, showing the cover art or placeholder presentation from Slice 048.
2. Enter audio-only automatically for audio files and by user toggle for video files; leaving the mode re-enables video at the same position without restarting playback, or reloads at the position if the engine requires it (document which).
3. Stop rendering when hidden: prove with the render resource counters and the frame counter that no frames are drawn in audio-only mode.
4. Tie in background playback: on Android, video playing in the background switches to audio-only (Slice 067 policy), tested with a mock lifecycle source and BLOCKED for device evidence.
5. Offer the toggle through the Action registry, menu, and an accessible control; the preference can be remembered per file when Slice 169 exists.
6. Tests: mock-first state logic, a headless real-mpv scenario showing the video track is off and audio continues, and a measurement note comparing CPU use with and without video decode on this PC.
NOT IN SCOPE: visualizations (Slice 101), audio effects.
ACCEPTANCE:
- [ ] Audio-only plays with video decoding off and no frames rendered (evidence).
- [ ] Switching back restores video at the same position.
- [ ] CPU comparison is recorded; Android behavior is BLOCKED pending a device.
- [ ] CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R audio_only --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(playback): add audio-only mode
````

### Slice 176 — User themes (data only), accent color, density

````text
EXECUTE SLICE 176 — User themes   [Addendum | Needs: 046, 057 | Insert after: 057]
GOAL: Let users change colors and density with theme files that can only override token values.
INSTRUCTIONS:
1. Define a versioned JSON theme format that can only override tokens (colors, accent, density multiplier, radii, motion scale); no scripts, no QML, no external files, URLs, or fonts; apply strict validation with size caps and warn about unknown keys.
2. Check contrast on load using the same rules as the checker from Slice 046; reject or warn on low-contrast themes, and the High-Contrast theme can never be overridden.
3. Add an app-layer loader, import and export through the file-picker abstraction, a theme list with remove, and storage in the app data theme folder (portable-mode aware).
4. Add an accent color picker and a density selector (compact, comfortable, spacious) that update the tokens live in the Preferences screen (tokens-only QML, qmllint 0 warnings).
5. Tests: a validation corpus (malformed, huge, hostile, unknown versions), the contrast gate, live switching under the offscreen platform, and seed entries added to the fuzz corpus.
6. Write docs/user/THEMES.md with a working example theme file.
NOT IN SCOPE: custom QML skins, a theme store, user fonts.
ACCEPTANCE:
- [ ] A valid theme changes the UI live; invalid or low-contrast themes are rejected or warned about.
- [ ] A theme file cannot reference anything outside the token set.
- [ ] qmllint 0 warnings; token lint passes; CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R user_themes --output-on-failure`; `python tools/scripts/check-contrast.py`
COMMIT: feat(ui): add user themes, accent color, and density
````

### Slice 177 — Render quality profiles

````text
EXECUTE SLICE 177 — Render quality profiles   [Addendum | Needs: 042, 102 | Insert after: 102]
GOAL: Offer honest quality/performance profiles for scaling and rendering, based on measurements.
INSTRUCTIONS:
1. Inventory what the pinned mpv 0.42 render path supports for scaling and rendering (scalers, debanding, interpolation, and similar) from the installed documentation and show the evidence; do not offer an "output resolution" or "decoder quality" control the engine cannot honor.
2. Define profiles Fast, Balanced (default), and Quality as typed sets of engine options with a validated mapping, capability-gated per platform and render path (the libmpv render API on Windows versus Linux and Android may differ).
3. Measure each profile on this PC with the stats overlay and benchmark scenarios (frame time, dropped frames, CPU, GPU use where available) on 1080p and 4K generated fixtures, record the results in docs/perf/RENDER_PROFILES.md with the hardware, and adopt the defaults only if the data supports them.
4. Add the profile selector to Preferences (Slice 057) with a short explanation and reset, tokens-only QML with qmllint 0 warnings; unsupported options are disabled.
5. Tests: mock-first mapping tests, and a windowed check (needs-hw;interactive-session-only) that each profile still renders correctly with the pixel and orientation checks.
NOT IN SCOPE: shaders loaded from files, HDR changes (Slice 102), upscalers requiring extra downloads.
ACCEPTANCE:
- [ ] Each profile applies and renders correctly on this PC (pixel evidence).
- [ ] Measured results are documented with hardware details and justify the default.
- [ ] Unsupported options are disabled; qmllint 0 warnings; CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R render_profiles --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(playback): add render quality profiles
````

### Slice 178 — Stream quality selection (HLS/DASH variants)

````text
EXECUTE SLICE 178 — Stream quality selection   [Addendum | Needs: 107, 112 | Insert after: 112]
GOAL: Choose Auto or a fixed variant for multi-variant HLS/DASH streams.
INSTRUCTIONS:
1. Define a `StreamVariant` model (id, bitrate, resolution, codec) and selection modes: Auto, Fixed variant, maximum resolution cap, and maximum bitrate cap, with validation and a capability flag.
2. Find how the pinned mpv 0.42 exposes variants (track list entries, stream-specific options) from its documentation and from experiments against local test streams, and show the evidence; if it cannot be done, report that and keep the capability false instead of guessing.
3. Build local multi-variant HLS and DASH test streams with ffmpeg served by the local test server from Slices 108 and 112, including a throttled variant to test stalls, and never use the internet in tests.
4. Switching keeps the position, is rate-limited to avoid re-buffer storms, and the current variant is shown in the stats overlay (Slice 107); Auto displays the chosen variant.
5. Add the quality menu in QML (tokens only, qmllint 0 warnings): hidden or disabled with an explanation for single-file and local sources.
6. Tests: mock-first selection logic and caps, and local-server scenarios for variant listing, switching, and stalls.
NOT IN SCOPE: DRM streams, extractor-based services, adaptive logic written by us.
ACCEPTANCE:
- [ ] Variants are listed from a local multi-variant stream and a selection takes effect (evidence).
- [ ] Caps and Auto behave as specified; local files show no quality menu.
- [ ] qmllint 0 warnings; CTest counts stated; CI green (I will confirm).
VERIFY: `ctest --preset dev-debug -R stream_quality --output-on-failure` then the full ctest and the pre-push checklist.
COMMIT: feat(playback): add stream quality selection
````

### Slice 179 — Multiple windows: design record only

````text
EXECUTE SLICE 179 — Multiple windows design   [Addendum | Needs: 080, 157 | Insert after: 162]
GOAL: Decide, with evidence, whether and how to support more than one player window. This slice writes a decision record only.
INSTRUCTIONS:
1. Write an ADR comparing options: several independent windows each with its own engine, a single engine with several views, and the existing "open in new instance" (Slice 080 `--new-instance`); tabs are explicitly excluded.
2. List the conflicts each option creates: audio focus and output, idle/power inhibition, media keys and OS now-playing identity (MPRIS/SMTC), single-instance forwarding, settings ownership, library and history writes from several windows, and memory use.
3. Identify the refactors required (composition root per window, engine pool, per-window view models) and the tests needed, with an effort estimate.
4. Recommend proceed or defer with measurable triggers (for example user demand after release, or a measured need), and describe the minimal alternative that already exists today.
NOT IN SCOPE: any code.
ACCEPTANCE:
- [ ] The ADR compares the options, lists the conflicts, and ends in a clear recommendation with triggers.
- [ ] No code or dependency changes are included.
VERIFY: ADR review; `git diff --stat` shows docs only.
COMMIT: docs(adr): add multiple-windows design record
````

---

## Patch 6 — Header, phase index, and "How to use this file"

1. In the title/status table, update the structure row to read: `179 slices (162 core + 17 addendum) in 14 build phases + Part 6`. If there is a status row, set it to: `Slices 001–045 complete (Phase 2 done; tag milestone/first-playable). Phase 3 not started.`
2. In the phase index table, add a **Status** column: `Done` for Phases 0–2, `Not started` for Phases 3–14, and a new row `Addendum (Part 6) — 163–179 — run at Insert-after positions — Not started`.
3. In "How to use this file", add these two steps near the top:
   - `0. Paste Part 3A once together with Part 3 (standing rules). It applies to every slice.`
   - `X. Addendum slices 163–179 live in Part 6. Do not run them at the end: each one states "Insert after: NNN". Run it right after that slice.`

## Patch 7 — Appendix A execution order

Append this list at the end of Appendix A (keep the existing spine above it):

````text
Execution order with addendum:
001–054, 164, 055–057, 176, 058–073, 172, 074–081, 165, 082–083, 174, 084–091, 167, 092, 169, 093, 171, 094, 170, 095–096, 168, 097–098, 175, 099–100, 163, 101–102, 177, 103–107, 166, 108–112, 178, 113–131, 173, 132–162, 179.
````

## Patch 8 — Add Appendix C

Append at the very end of the file:

````text
# Appendix C — Patch notes (setup-specific changes)

This file was patched after Phase 2 to match the verified setup and the user's feature list.

1. Part 3A added: standing rules and verified environment facts (Windows MSYS2 vs Linux CI, 60-second timeouts, mock-first, pre-push checklist, no values from memory, MET/NOT MET/BLOCKED).
2. Slice 046 replaced: one source of truth for tokens, contrast checker wired to CTest and CI, token-usage lint with a planted-violation proof, accent and density as tokens, reduced-motion only if a supported API is verified.
3. SETUP NOTE lines injected into Slices 047–179 (UI, LOGIC, ANDROID, WINDOWS, MACOS, LINUX, PLATFORM, CATALOG, ENGINE, NETWORK, PLUGIN, RUST, SECURITY, PERF, RELEASE, POST-MVP). They carry environment facts so each slice stays self-contained and paste-ready.
4. Instruction appends (no new instruction numbers): 049 (custom speed, skip intervals, exact/fast seek), 057 (skip intervals, seek mode, cache limits, per-file toggles), 096 (live chapter-list parsing), 097 (bookmark notes), 099 (balance, night mode, limiter rule), 112 (RTSP native rules), 133 and 134 (audit existing CI before adding).
5. Addendum Slices 163–179 added in Part 6 with Insert-after positions, so no existing number changed.
6. Reasons: Windows and Linux dependencies differ (MSYS2 rolling vs pinned); Linux CI mpv has no Lua; MinGW cannot run sanitizers; the repo is private so the agent cannot read CI; real hardware (Android device, Mac, AV receiver, certificates) is absent and those items must stay BLOCKED until the user supplies evidence.
````

## Patch 9 — Validate

Run this from the repo root with the MSYS2 Python, and fix anything it reports:

```python
import re
p = "docs/AI_AGENT_SLICES.md"
t = open(p, encoding="utf-8").read()
parts = re.split(r"(?m)^### Slice (\d{3}) — ", t)
nums = [int(n) for n in parts[1::2]]
bodies = parts[2::2]
problems = []
if nums != list(range(1, 180)):
    problems.append(("numbering", len(nums), nums[:3], nums[-3:]))
for n, b in zip(nums, bodies):
    for f in ["GOAL:", "INSTRUCTIONS:", "NOT IN SCOPE:", "ACCEPTANCE:", "VERIFY:", "COMMIT:"]:
        if f not in b:
            problems.append((n, "missing " + f))
    if "INSTRUCTIONS:" in b and "NOT IN SCOPE:" in b:
        ins = b.split("INSTRUCTIONS:")[1].split("NOT IN SCOPE:")[0]
        cnt = len(re.findall(r"(?m)^\d+\. ", ins))
        if not (4 <= cnt <= 8):
            problems.append((n, "instructions=" + str(cnt)))
print("slices:", len(nums))
print("problems:", problems[:20], "total:", len(problems))
```

Expected: `slices: 179`, `problems: [] total: 0`, and `grep -c "^### Slice" docs/AI_AGENT_SLICES.md` prints `179`.