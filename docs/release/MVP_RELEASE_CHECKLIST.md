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

## 2. External Release Blockers (Maintainer Action Required)

- **BLOCKED:** Production signing certificates & accounts (`Authenticode`, `Apple Developer ID + notarization`, `Google Play App Signing`, `GPG release key`) are not configured (`docs/release/SIGNING.md`).
- **BLOCKED:** Final name/trademark clearance (Slice 002) and legal LGPL/GPL audit of the exact shipped MSYS2 `libmpv`/`FFmpeg` binaries.
- **BLOCKED:** Clean-VM install/upgrade/uninstall QA matrix (`docs/qa/INSTALL_MATRIX.md`) and tagged CI artifact publication.
