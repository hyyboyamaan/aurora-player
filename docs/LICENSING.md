# Licensing Strategy & Dependency Audit (Decision Pending)

> **Disclaimer**: This document is an engineering planning aid, **not legal advice**. No statement here is a legal conclusion. **Qualified legal counsel must review all license choices, dependency linkages, patent risks, and distribution terms before any public or app-store release.**

## 1. Decision Status

- **Project Codename**: Aurora Player *(provisional codename)*
- **Application License Decision**: **PENDING**
- **Owner**: Project Maintainer(s)
- **Deadline**: **Before Slice 021** (prior to integrating external dependencies into the build)

## 2. Candidate Application License Comparison

*The summary below outlines general characteristics to investigate with counsel when selecting the license for Aurora Player (provisional codename) application code.*

| Criterion | MIT | Apache-2.0 | GPL-family (LGPLv3 / GPLv3) |
|---|---|---|---|
| **Patent Grant** | No explicit patent grant. | Explicit patent grant + retaliation/termination clause. | Explicit patent grant in GPLv3 / LGPLv3. |
| **Copyleft Scope** | Permissive (minimal notice preservation). | Permissive (notice + patent/notice preservation). | LGPLv3: library/modification copyleft; GPLv3: strong copyleft across combined work. |
| **App-Store Compatibility** | Generally compatible with major stores (notice requirements apply). | Generally compatible with major stores (notice requirements apply). | Store terms (e.g., Apple App Store) often raise friction with GPLv3 distribution; requires counsel review. |
| **Contributor Friction** | Very low; widely understood. | Low; clear patent terms, slightly longer notices. | Moderate; some downstream commercial/enterprise contributors avoid GPLv3. |
| **Qt / libmpv / FFmpeg Linkage** | Permissive app code can link dynamically to LGPL components (subject to LGPL obligations), but cannot be combined into a GPL-only binary without respecting GPL terms on the combined work. | Generally compatible with GPLv3/LGPLv3; Apache-2.0 is widely treated as incompatible with GPLv2-only (verify exact `libmpv`/FFmpeg component versions). | Directly aligns with GPL/LGPL components, though GPLv3 choice imposes copyleft on all application source and plugins. |

## 3. Dependency Obligations to Investigate

1. **Qt 6**:
   - Open-source (LGPLv3 / GPLv3) vs. commercial license.
   - Exact Qt modules used (some add-on modules are GPLv3-only rather than LGPLv3).
   - Dynamic vs. static linking obligations (LGPLv3 user-relinking, license notices, source offer).
2. **libmpv / mpv**:
   - Build configuration flags determine whether the resulting `libmpv` binary is LGPLv2.1+ or GPLv2+/GPLv3 (e.g., `--enable-lgpl` vs. default GPL build).
   - Dynamic vs. static linking and corresponding source-offer obligations.
3. **FFmpeg**:
   - Which FFmpeg libraries/components are enabled (LGPL base vs. `--enable-gpl` / `--enable-version3` / `--enable-nonfree` and external libraries such as `x264`/`x265`).
   - Exact build configuration and source-archive retention for distributed binaries.
4. **Codecs & Patents**:
   - Distinguish OS/hardware-provided decoders from bundled software decoders.
   - Evaluate patent-encumbered codecs and regional distribution implications with counsel.
5. **Fonts & Icons**:
   - Verify license terms (e.g., SIL OFL-1.1, Apache-2.0, MIT, CC-BY) and embedding/attribution requirements; record every asset in [`docs/ASSETS.md`](ASSETS.md).

## 4. Dependency Audit Checklist

| Component | Version | License (SPDX) | Link Mode (Static / Dynamic) | Source-Offer Needed | Status |
|---|---|---|---|---|---|
| **Qt 6** (`Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`) | `>= 6.5` *(pinned in Slice 027)* | `LGPL-3.0-only` *(verify per distribution)* | Dynamic | Yes *(LGPL-3.0)* | AUDITED *(pending counsel)* |
| **libmpv** | `0.39.0` *(API 2.x; pinned in Slice 030)* | `LGPL-2.1-or-later` (with `-Dgpl=false`) **or** `GPL-2.0-or-later` (default) | Dynamic (`Aurora::mpv` PRIVATE in `src/playback/mpv/`) | Yes *(LGPL/GPL binary distribution)* | AUDITED — **GPL flag impacts app license choice** |
| **FFmpeg** (via `libmpv`) | `>= 6.1` *(required by mpv 0.39.0)* | `LGPL-2.1-or-later` (default) **or** `GPL-2.0-or-later` (`--enable-gpl` / `x264`/`x265`) | Dynamic *(via `libmpv`)* | Yes *(source offer required)* | AUDITED — **verify build flags before release** |
| **SQLite** | `3.55.0` *(amalgamation pinned in Slice 084)* | `blessing` *(Public Domain)* | Static (`aurora_sqlite3`) | No *(Public Domain)* | AUDITED |
| **Fonts & Icons** | TBD (see `docs/ASSETS.md`) | TBD (per asset) | Bundled resource | No *(attribution/license text as required)* | PENDING |
| **Catch2** *(test-only)* | `3.7.1` | `BSL-1.0` | Static (`AURORA_BUILD_TESTS=ON` only) | No | AUDITED *(not shipped)* |
| **Android `libmpv` + `FFmpeg`** *(Slice 063)* | `v0.42.0` / `n7.1` | `LGPL-2.1-or-later` (`--disable-gpl` / `-Dgpl=false`) or `GPL-2.0-or-later` | Dynamic (`.so` in `jniLibs/arm64-v8a`) | Yes *(APK binary distribution)* | PENDING on-device Go/No-Go (ADR-0012) |

## 5. SPDX Header Policy & Future CI Task

- **SPDX Header Policy**: Once the application license is decided (before Slice 021), every source, header, QML, and script file in the repository must include a standardized `SPDX-License-Identifier:` comment header (e.g., `// SPDX-License-Identifier: <CHOSEN-SPDX-ID>`).
- **CI Follow-Up Task (Later CI Slice)**: Add an automated `reuse lint` (REUSE Specification) / SPDX license-header verification job to CI so missing or inconsistent license headers fail the build.
