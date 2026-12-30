# Aurora Player MVP Release Checklist (Slice 157)

## 1. Engineering Readiness (Verified Locally)

| Criterion | Evidence | Status |
|---|---|---|
| Core playback, queue, subtitles, audio, chapters, A-B loop | `playback.*`, `app.*` CTest suites | **MET** |
| Library catalog, search, thumbnails, playlists, bookmarks | `catalog.*`, `persistence.sqlite` CTest suites | **MET** |
| UI, shortcuts, fullscreen, HiDPI, onboarding, reduced motion, a11y | `ui.*`, `policy.check_contrast`, `policy.lint_qml_tokens`, `qmllint` | **MET** |
| Threat model, redacting logs, input hardening, fuzz smoke, soak, supply-chain gate | `docs/security/THREAT_MODEL.md`, `domain.*`, `security.fuzz_smoke`, `reliability.soak_smoke`, `policy.supply_chain_gate` | **MET** |
| SBOM, third-party notices, reproducibility, RC gate, templates | `tools/license-audit/verify-artifacts.sh`, `tools/release/repro-check.sh`, `tools/release/rc-gate.py` | **MET** |
| User & Developer documentation + i18n/locale tests | `docs/user/README.md`, `docs/contributor/README.md`, `app.i18n`, `app.locale` | **MET** |
| Local MSYS2 binary configuration inventory | `pacman -Qi mingw-w64-ucrt-x86_64-{mpv,ffmpeg}`: `mpv 0.42.0-2` (`GPL-2.0-or-later`), `ffmpeg 9.1-2` (`GPL-3.0-or-later`, `--enable-gpl --enable-version3`) | **AUDITED** *(requires GPL-3.0+ compliance or custom LGPL rebuild before distribution)* |

## 2. External Release Blockers (Maintainer Action Required)

- **BLOCKED:** Production signing certificates & accounts (`Authenticode`, `Apple Developer ID + notarization`, `Google Play App Signing`, `GPG release key`) are not configured (`docs/release/SIGNING.md`).
- **BLOCKED:** Final name/trademark clearance (Slice 002), application license selection (`docs/LICENSING.md`), and legal sign-off on GPL-3.0+ obligations vs. custom LGPL-only `libmpv`/`FFmpeg` rebuild.
- **BLOCKED:** Clean-VM install/upgrade/uninstall QA matrix (`docs/qa/INSTALL_MATRIX.md`) and tagged CI artifact publication (`tools/release/verify-published.sh <tag>`).
