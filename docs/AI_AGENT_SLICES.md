# Aurora Player — Agent Execution Blueprint

**A free, open-source, cross-platform media player (Windows, macOS, Linux, Android)**

| | |
|---|---|
| **Codename** | Aurora Player (provisional — trademark review required before public launch) |
| **Promise** | Fast, polished, privacy-respecting playback. No ads, no tracking, no subscription, no lock-in. |
| **Status** | Slices 001–045 complete (Phase 2 done; tag milestone/first-playable). Phase 3 not started. |
| **Structure** | 179 slices (162 core + 17 addendum) in 14 build phases + Part 6 |

---

## How to use this file

0. Paste **Part 3A** once together with Part 3 (standing rules). It applies to every slice.
X. Addendum slices 163–179 live in Part 6. Do not run them at the end: each one states "Insert after: NNN". Run it right after that slice.
1. Paste **Part 3 (Master Instructions)** into the agent **once** as project-level instructions. Also commit it as `AGENTS.md` during Slice 007.
2. Paste **one slice block at a time** (the fenced block under each `### Slice NNN` heading). Never paste two slices in one task.
3. After each slice, review the agent's evidence report (Part 4 protocol), commit, then move on.
4. Do not skip a slice marked as a dependency. Do not start a phase before the previous phase's **Phase Gate** is green.
5. Every slice has **4–8 numbered instructions**, explicit **NOT IN SCOPE** fences, checkable **ACCEPTANCE** items, **VERIFY** commands, and a **COMMIT** message.

### Phase index

| Phase | Name | Slices | Gate (must pass before next phase) | Status |
|---|---|---|---|---|
| 0 | Framing & repository bootstrap | 001–012 | CI green on one host; docs + AGENTS.md merged | Done |
| 1 | Domain contracts & application skeleton | 013–028 | All domain unit tests pass; Qt shell launches | Done |
| 2 | Playback backend & first playable build | 029–045 | Fixture plays from clean checkout on desktop | Done |
| 3 | Core user experience (desktop) | 046–061 | Usable player; accessibility baseline audited | Not started |
| 4 | Android (validate early) | 062–072 | Playback survives lifecycle + rotation on device | Not started |
| 5 | Desktop platform integration | 073–083 | Installable, associable builds on Win/macOS/Linux | Not started |
| 6 | Media catalog & library | 084–095 | Large-catalog scan + browse stays responsive | Not started |
| 7 | Playback power features | 096–108 | Unsupported features degrade honestly | Not started |
| 8 | Network, subtitles, advanced I/O | 109–117 | Threat models exist before any network feature ships | Not started |
| 9 | Plugin system (defer until core stable) | 118–123 | Plugins off by default; sandbox proven | Not started |
| 10 | Optional Rust services | 124–128 | Only if justified by profiling/safety evidence | Not started |
| 11 | Security, reliability, performance | 129–142 | Sanitizers/fuzz/benchmarks green; budgets documented | Not started |
| 12 | Localization, docs, polish | 143–149 | Docs match UI; a11y round 2 passed | Not started |
| 13 | Release engineering | 150–157 | RC gate passes; MVP released | Not started |
| 14 | Post-MVP validation & roadmap | 158–162 | Evidence-based roadmap published | Not started |
| Addendum (Part 6) | — | 163–179 | Run at Insert-after positions | Not started |

---

# Part 1 — Product, architecture, and governance

## 1.1 Product definition

Build a modern media player that aims to exceed VLC in usability, visual quality, responsiveness, discoverability, and thoughtful workflows — **without** promising to outperform VLC in every codec, device, or workload. VLC is a mature project with decades of compatibility work. Superiority must be earned through benchmarks, compatibility testing, and user research. "Better than VLC" is an internal aspiration; publish only measured claims.

### Product principles

1. **Playback first** — reliable audio/video, sync, seeking, and recovery outrank decorative features.
2. **Fast by design** — hardware decode where supported, efficient rendering, bounded queues, minimal idle CPU, no unnecessary background services.
3. **Beautiful but practical** — refined UI, accessible controls, keyboard-first desktop, touch-first Android.
4. **Privacy by default** — offline playback works without network; no telemetry by default; no ads; no account requirement.
5. **Open and auditable** — source available, reproducible-ish builds, dependency inventory, license notices, transparent releases.
6. **Cross-platform without pretending platforms are identical** — shared playback/domain logic; platform-specific integration where it improves reliability.
7. **Incremental and testable** — each slice has narrow scope, acceptance criteria, and a clean commit.
8. **Resilient** — malformed media, missing files, corrupt subtitles, and decoder failures must not crash the app.

## 1.2 Architecture

### Stack

| Technology | Role |
|---|---|
| **C++20/23** | Application core, playback integration, platform adapters, performance-critical code |
| **Qt 6 + Qt Quick/QML** | Shared UI shell. Verify module availability, licensing, and per-target deployment before release |
| **libmpv** | Initial playback engine behind a stable `PlaybackEngine` interface. Verify build/render integration per target (especially Android) |
| **FFmpeg libraries** | Codec/container ecosystem via the engine and/or narrowly-scoped inspection. No duplicate decode stacks without measured reason |
| **Rust (stable)** | *Optional*, isolated services (metadata/indexing workers, future plugin host). Never in the MVP playback hot path |
| **CMake + Ninja** | Build orchestration |
| **SQLite** | Catalog, watch state, playlists, settings metadata; explicit migrations |
| **JSON** | Config import/export and stable service messages |
| **Python** | Dev-only tooling: fixtures, benchmark analysis, release scripts. Not shipped |
| **Bash / PowerShell** | CI and developer scripts |
| **Kotlin** | Android glue only: intents, SAF, foreground service, notification, audio focus, lifecycle |
| **Objective-C++** | macOS glue only: menus, security-scoped bookmarks, file-open, native services |

### Layers

1. **UI shell (Qt Quick/QML)** — library, player controls, settings, dialogs, responsive layout, accessibility.
2. **Application/domain (C++)** — use cases, playback state machine, queue, playlists, settings, catalog interfaces.
3. **Playback adapter (C++)** — wraps libmpv; translates events/properties; owns lifecycle; enforces thread rules.
4. **Media engine (libmpv/FFmpeg)** — demux, decode, A/V output, subtitles, filters, hardware decode.
5. **Platform adapters** — Android lifecycle/audio focus/storage; Windows associations/installer; macOS bookmarks/menus; Linux integration.
6. **Persistence** — SQLite with migrations; settings and recents.
7. **Optional Rust services** — isolated worker; only after profiling and security review.
8. **Quality/release infrastructure** — CI matrix, tests, benchmark fixtures, license audit, packaging, update metadata.

> ### ⚠ Architectural rule (never violate)
> The UI must **not** call libmpv APIs. UI talks to application services; the playback adapter owns all engine interaction. The interface stays stable so the engine can be replaced or supplemented later.

### Repository layout

```text
aurora-player/
  apps/
    desktop/                 # Qt Quick app shell, desktop entry point
    android/                 # Android project, minimal Kotlin glue
  src/
    app/                     # application orchestration / use cases
    domain/                  # playback, queue, playlist, settings models
    playback/
      interface/             # PlaybackEngine contract
      mpv/                   # libmpv adapter
    platform/
      common/ windows/ macos/ linux/ android/
    catalog/                 # library interfaces + persistence
    rust-services/           # optional Rust crates, initially isolated
  ui/qml/{components,screens,themes}/
  tests/{unit,integration,playback,fixtures}/   # fixtures = manifests; no copyrighted media
  tools/{scripts,benchmarks,license-audit}/
  docs/{architecture,decisions,user,contributor}/
  packaging/{windows,macos,linux,android}/
  .github/workflows/
  CMakeLists.txt  CMakePresets.json  LICENSE  CONTRIBUTING.md
  CODE_OF_CONDUCT.md  SECURITY.md  THIRD_PARTY_NOTICES.md  AGENTS.md
```

## 1.3 MVP scope

**Must-have:** open file/folder/drag-drop (desktop); Android SAF + content URIs; play/pause/seek/volume/mute/speed/fullscreen/next/previous/queue; audio + subtitle track selection, external subtitles, subtitle/audio delay; basic playlist + resume; responsive UI, keyboard shortcuts, touch gestures; hardware-decode detection with safe fallback; crash-safe settings, readable errors, accessibility baseline; Windows/macOS/Linux builds + Android APK/AAB; no ads, no forced network, no telemetry; automated tests, license notices, user docs, release packages.

**Post-MVP (not blockers):** library scanning + thumbnails; subtitle search (consented, legally reviewed); cast/SMB/WebDAV/DLNA; equalizer/visualization/video filters; chapters/bookmarks/AB-repeat/frame-step; PiP + background audio; plugins (signed, permissioned, off by default); themes; opt-in self-hostable sync; remote/TV mode; AI features only as optional, local-first, never a playback dependency.

## 1.4 Performance targets (provisional — validate on defined reference hardware)

- Cold launch < 2.5 s on defined mid-range hardware.
- Ordinary UI interaction latency < 100 ms.
- Idle-playback UI CPU: establish per-platform baseline; target low single-digit %.
- Memory budgets: set per platform/device class after measuring 1080p and 4K media.
- Seek < 300 ms for representative local files where engine/media permits.
- No avoidable frame drops on supported HW paths; **report** measured drops, never hide them.
- No scanning/indexing after the user disables it.
- Every performance claim cites reproducible conditions and fixtures.

## 1.5 Governance rules for agents

- Every slice starts by reading `AGENTS.md`, ADRs, open issues, and relevant source.
- State a brief plan + expected file list, then implement only that slice.
- No unrelated rewrites, casual public-API renames, or unjustified dependencies.
- Write/update tests with the implementation; run formatter, static checks, targeted tests.
- If build/tests can't run, state the exact reason; never claim success.
- Before commit: inspect `git diff`; ensure no secrets, generated artifacts, media samples, or license-incompatible code.
- Conventional commits: `feat(area):`, `fix(area):`, `test(area):`, `docs(area):`, `chore(area):`, `perf(area):`, `refactor(area):`.
- ADR required for changes to core architecture, dependencies, licensing, or data model.
- Prefer small PRs; one agent per module at a time.
- Never invent APIs: inspect upstream headers/docs; pin tested dependency versions.

## 1.6 Licensing & identity cautions

- Choose the project license after reviewing compatibility goals (MIT/Apache-2.0 vs GPL-family). Project decision, **not legal advice**.
- Qt, FFmpeg, and libmpv licensing depends on modules, build flags, and linked components — audit every shipped binary.
- Maintain SPDX identifiers, third-party inventory, source offers/links, notices, SBOM.
- Don't bundle codecs/libraries without checking licenses, patents, platform rules, and build flags.
- No VLC branding/logo or implied endorsement. Run a name/trademark search before finalizing the name.

## 1.7 Skillset map (humans review correctness, security, licensing, releases)

| Area | Skills |
|---|---|
| Core engineering | C++20/23 (RAII, ownership, concurrency, atomics, ABI), Qt 6 (QObject, QML, event loop, threading), CMake/Ninja/cross-compilation, Rust FFI, C literacy for libmpv/FFmpeg, profiling |
| Media engineering | Containers (MP4/MKV/WebM/TS), codecs (H.264/HEVC/AV1/VP9/AAC/Opus/FLAC), A/V sync, clocks, seeking, HW decode (D3D11VA, VideoToolbox, VA-API, MediaCodec), color/HDR, subtitles (SRT/ASS/WebVTT), audio output, test-media curation |
| UI/UX/a11y | QML responsive layout, desktop + touch interaction, theming, reduced motion, screen readers, contrast, usability testing |
| Platform | Windows (MSVC, installers, signing), macOS (Xcode, notarization, bookmarks), Linux (Flatpak/AppImage/deb/rpm, portals), Android (NDK, JNI, SAF, foreground services) |
| Data/security | SQLite migrations, untrusted-input parsing, threat modeling, CVE review, fuzzing, sanitizers, path traversal / URL / archive safety |
| Testing | Unit/integration/e2e, one primary C++ framework (Qt Test **or** GoogleTest **or** Catch2), benchmarking, fuzzing, ASan/UBSan/TSan, CI matrix |
| DevOps/community | Git workflows, GitHub Actions, packaging, signing, SBOM, semver, issue templates, security policy |
| Agent orchestration | Narrow slicing, context discipline, verifying output, detecting hallucinated APIs, diff review, durable handoff notes |

**Minimum review roles:** C++/Qt architect · media playback engineer · Android/platform engineer · UI/UX + accessibility reviewer · QA/performance engineer · security + license reviewer · release/CI maintainer.

---

# Part 2 — Reference links (verify versions at implementation time)

- Qt supported platforms: https://doc.qt.io/qt-6/supported-platforms.html
- Qt app development: https://doc.qt.io/qt-6/solutions-for-application-development.html
- libmpv embedding: https://github.com/mpv-player/mpv/blob/master/DOCS/man/libmpv.rst
- FFmpeg legal: https://www.ffmpeg.org/legal.html · general: https://ffmpeg.org/general.html
- CMake: https://cmake.org/documentation/ · Rust: https://www.rust-lang.org/learn · SQLite: https://www.sqlite.org/docs.html

---

# Part 3 — Master instructions (paste ONCE, before Slice 001)

````text
You are a senior cross-platform media-player engineering agent building "Aurora Player" (provisional codename) slice by slice.

ARCHITECTURE (non-negotiable):
- Qt 6 / Qt Quick (QML) UI -> C++20 application/domain layer -> PlaybackEngine interface -> libmpv adapter -> platform adapters -> SQLite persistence. Rust only in isolated services and only when a slice explicitly calls for it.
- The UI and domain layers NEVER include libmpv headers or call mpv APIs. Only src/playback/mpv/ may.
- The app is ad-free, telemetry-free by default, open source, and fully functional offline for local playback.

PER-SLICE PROTOCOL:
1. PREFLIGHT: read AGENTS.md, docs/architecture, relevant ADRs, `git status`, and the code you will touch. If a prerequisite slice is missing or broken, STOP and report the blocker. Do not improvise around it.
2. PLAN: write a concise plan and the exact list of files you expect to create/modify.
3. IMPLEMENT: only the requested slice. Honor the slice's NOT IN SCOPE list. No unrelated cleanup, renames, or new dependencies without justification (and an ADR when required).
4. TEST: add/update tests alongside code. Run formatter, static checks, build, and targeted tests.
5. EVIDENCE: list the exact commands you ran and their real pass/fail output. Never claim a test passed unless you ran it. If something cannot run, say exactly why.
6. DIFF REVIEW: inspect `git diff` for scope creep, unsafe code, secrets, generated artifacts, media samples, license problems, and new warnings.
7. COMPLETION: mark every ACCEPTANCE item individually as MET / NOT MET / BLOCKED with evidence.
8. HANDOFF: state the next slice number and any blocker or follow-up.
Commit only when the slice says so, using the slice's conventional-commit message.

NEVER: invent library APIs (check upstream headers/docs and pinned versions), log raw user paths/URLs/credentials, add telemetry, commit signing keys or media samples, or execute shell commands built from user input.
````

---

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

---

# Part 4 — Slice report format (what the agent must answer with)

1. **Understanding** — one paragraph.
2. **Plan** — steps + expected files.
3. **Implementation** — scoped changes.
4. **Tests** — added/updated + commands run.
5. **Evidence** — exact commands with real results.
6. **Diff review** — API, architecture, security, licensing, migration impact.
7. **Completion** — each acceptance item MET / NOT MET / BLOCKED.
8. **Handoff** — next slice + blockers.

### Definition of done (every slice)

- Scope implemented and reviewed; acceptance met or explicitly blocked.
- Tests exist and ran where feasible; no new warnings without justification.
- Formatting + static checks pass; ADR/docs updated if architecture changed.
- No secrets, unlicensed media, or accidental telemetry.
- Diff small enough for a human to review.

### Parallel work policy

Parallelize only after contracts exist. Safe lanes: QML design system/components · packaging scripts · fixture metadata/test harness · docs + license inventory. **Do not** parallelize edits to the playback state machine, engine-adapter lifecycle, or shared domain interfaces without a single assigned owner and an agreed API.

---

# Part 5 — Slices

**Slice block format.** Each block below is a single paste. Fields: **Phase · Needs** (prerequisite slices), **GOAL**, **INSTRUCTIONS** (4–8), **NOT IN SCOPE**, **ACCEPTANCE**, **VERIFY**, **COMMIT**.

## Phase 0 — Framing & repository bootstrap

### Slice 001 — Product charter

````text
EXECUTE SLICE 001 — Product charter   [Phase 0 | Needs: none]
GOAL: Create docs/PRODUCT_CHARTER.md as the single source of truth for what is and is not being built.
INSTRUCTIONS:
1. Create docs/PRODUCT_CHARTER.md with sections: Vision, Target users (at least 4 personas), Principles (the 8 from the blueprint), MVP, Post-MVP, Non-goals, Platform targets, Success metrics.
2. Platform targets must list Windows, macOS, Linux, Android with a minimum OS version placeholder each, marked "to be validated in Slice 062/073/075/077".
3. Success metrics must be measurable (cold-launch time, seek latency, crash-free sessions, compatibility-report pass rate) and each must name how it will be measured. Mark every number as provisional.
4. Explicitly state: no unsupported superiority claims over VLC or any other player; competitor comparisons only via published benchmarks.
5. Include a non-goals list (e.g., no ads, no mandatory accounts, no mandatory cloud, no AI as a playback dependency, no DRM circumvention).
6. Add a one-table MVP vs Post-MVP split that matches blueprint §1.3.
NOT IN SCOPE: code, build files, logos, naming decisions (Slice 002), license choice (Slice 003).
ACCEPTANCE:
- [ ] Charter is internally consistent and under ~3 pages.
- [ ] MVP and future scope are clearly separated.
- [ ] No superiority claims; metrics are measurable and provisional.
VERIFY: `markdownlint docs/PRODUCT_CHARTER.md` (if configured) or visual review; `git diff --stat`.
COMMIT: docs(charter): add product charter
````

### Slice 002 — Project identity and naming rules

````text
EXECUTE SLICE 002 — Project identity & naming rules   [Phase 0 | Needs: 001]
GOAL: Treat "Aurora Player" strictly as a provisional codename and document identity rules before any branding spreads.
INSTRUCTIONS:
1. Create docs/IDENTITY.md stating "Aurora Player" is a temporary codename with a status field (provisional).
2. Document a name-selection checklist: trademark search (USPTO/EUIPO/WIPO), domain/package-name availability (GitHub org, Flathub ID, Play Store, winget, Homebrew), search-engine collision check, pronounceability, localization problems.
3. Define reverse-domain app ID policy (e.g., org.example.aurora placeholder) and require it to live in ONE CMake variable so a rename is a one-line change.
4. Explicitly prohibit: VLC logo/cone/branding, similar iconography, any wording implying endorsement or affiliation.
5. Define asset rules: only original or properly-licensed icons/fonts; record license + source for every asset in docs/ASSETS.md.
6. Add a "rename procedure" section listing every place the name appears (to be kept up to date).
NOT IN SCOPE: designing a logo, buying domains, legal conclusions, final name choice.
ACCEPTANCE:
- [ ] Codename is marked provisional everywhere it appears.
- [ ] Identity rules and the rename procedure exist.
- [ ] VLC branding/endorsement prohibition is explicit.
VERIFY: `grep -rn "Aurora" docs/` shows only provisional-labelled usage.
COMMIT: docs(identity): document codename status and naming rules
````

### Slice 003 — License strategy

````text
EXECUTE SLICE 003 — License strategy (decision pending)   [Phase 0 | Needs: 001]
GOAL: Record licensing options and an actionable audit checklist; do NOT finalize the license.
INSTRUCTIONS:
1. Create docs/LICENSING.md comparing MIT, Apache-2.0, and GPL-family (GPLv3/LGPL) for application code across: patent grant, copyleft scope, app-store compatibility, contributor friction, compatibility with Qt/libmpv/FFmpeg linkage.
2. List obligations to investigate for Qt (open-source vs commercial, modules used), libmpv/mpv (build flags decide LGPL vs GPL), FFmpeg (LGPL vs GPL components, external libs), codecs/patents, fonts, icons.
3. Create an audit checklist table: component | version | license (SPDX) | link mode (static/dynamic) | source-offer needed | status.
4. Specify SPDX header policy (`SPDX-License-Identifier:`) and add a `reuse`/license-header check task for a later CI slice.
5. Record the license decision as PENDING with an owner and a deadline slice (before Slice 021 dependency integration).
6. State plainly that this is not legal advice and qualified counsel must review before release.
NOT IN SCOPE: adding a LICENSE file, legal conclusions, bundling any dependency.
ACCEPTANCE:
- [ ] Decision recorded as pending with an actionable checklist.
- [ ] No legal conclusions stated as fact.
VERIFY: visual review; `git diff --stat`.
COMMIT: docs(licensing): add license options and audit checklist
````

### Slice 004 — Architecture overview

````text
EXECUTE SLICE 004 — Architecture overview   [Phase 0 | Needs: 001]
GOAL: Document layers, dependency direction, thread/process ownership, and platform boundaries.
INSTRUCTIONS:
1. Create docs/architecture/OVERVIEW.md describing all 8 layers from blueprint §1.2 with the responsibility and forbidden dependencies of each.
2. Add a dependency-direction diagram (Mermaid or ASCII) showing UI -> application -> domain -> interfaces <- adapters; mark that no arrow ever points from UI/domain to libmpv.
3. Document thread ownership: which thread owns QML/UI, the engine handle, the mpv event loop, SQLite connections, and worker pools. Mark open questions for Slice 023.
4. Document process boundaries (single process for MVP; future isolated Rust/plugin processes) and platform-adapter boundaries.
5. Add a "forbidden includes" table (e.g., <mpv/client.h> only in src/playback/mpv/) that a later CI check can enforce.
6. List explicit extension points: second engine, Rust worker, plugin host.
NOT IN SCOPE: implementation code, CMake targets.
ACCEPTANCE:
- [ ] UI cannot depend on libmpv per the doc; boundaries are unambiguous.
- [ ] Forbidden-include table exists.
VERIFY: render Mermaid locally or visual review.
COMMIT: docs(architecture): add architecture overview
````

### Slice 005 — ADR template and initial ADRs

````text
EXECUTE SLICE 005 — ADR template & initial ADRs   [Phase 0 | Needs: 004]
GOAL: Establish decision records for the foundational choices.
INSTRUCTIONS:
1. Create docs/decisions/0000-template.md with: Title, Status (proposed/accepted/superseded), Date, Context, Decision, Alternatives considered, Consequences/tradeoffs, Revisit triggers.
2. Add ADR-0001 Qt 6/QML UI (alternatives: Flutter, Compose Multiplatform, native per platform, Electron/Tauri).
3. Add ADR-0002 C++ application core (alternatives: Rust core, Kotlin Multiplatform).
4. Add ADR-0003 libmpv as the initial engine behind PlaybackEngine (alternatives: raw FFmpeg, GStreamer, Qt Multimedia, libVLC).
5. Add ADR-0004 SQLite persistence and ADR-0005 optional isolated Rust services (with explicit "Rust not in MVP hot path").
6. Each ADR must have a number, ISO date, status, at least two alternatives with honest tradeoffs, and at least one measurable revisit trigger. Add docs/decisions/README.md index.
NOT IN SCOPE: implementing any decision; changing status to accepted for unvalidated choices (libmpv-on-Android stays "proposed").
ACCEPTANCE:
- [ ] Five ADRs + template + index exist, numbered and dated.
- [ ] Revisit triggers are concrete.
VERIFY: `ls docs/decisions`; link check.
COMMIT: docs(adr): add template and foundational ADRs
````

### Slice 006 — Repository structure

````text
EXECUTE SLICE 006 — Repository skeleton   [Phase 0 | Needs: 004, 005]
GOAL: Create the directory layout with minimal tracked placeholders.
INSTRUCTIONS:
1. Create every directory from blueprint §1.2 layout, adding `.gitkeep` only to otherwise-empty directories.
2. Add a README.md in each top-level area (apps, src, ui, tests, tools, docs, packaging) stating purpose, allowed dependencies, and owner role.
3. Create root README.md with project status, codename disclaimer, build status placeholder, and links to charter/architecture/ADRs.
4. Add .gitignore (build dirs, IDE files, Gradle/Cargo targets, *.user, generated translations) and .gitattributes (normalize line endings; mark binary types).
5. Add tests/fixtures/README.md stating fixtures are manifests/generators only and copyrighted media must never be committed.
6. Verify no binaries or generated files are tracked.
NOT IN SCOPE: CMake targets, source files, CI.
ACCEPTANCE:
- [ ] Structure matches the architecture doc.
- [ ] No generated binaries committed.
VERIFY: `git ls-files | head -100`; `git ls-files | xargs file | grep -i executable` returns nothing.
COMMIT: chore(repo): create repository skeleton
````

### Slice 007 — AGENTS.md

````text
EXECUTE SLICE 007 — AGENTS.md   [Phase 0 | Needs: 006]
GOAL: Commit the standing agent instructions so every future session inherits them.
INSTRUCTIONS:
1. Create root AGENTS.md containing the Part 3 master instructions, adapted to repo paths.
2. Add a "Slice discipline" section: one slice per task, NOT IN SCOPE respected, stop-on-missing-prerequisite.
3. Add "Verification rules": exact commands + real output; forbid unverified claims; require stating when something couldn't run.
4. Add "Dependency rules": justify, pin, record license in docs/LICENSING.md checklist, ADR if architectural.
5. Add "Forbidden" list: telemetry, raw path/URL/credential logging, committed media or keys, shell execution of user input, UI-to-libmpv calls.
6. Add repo conventions: commit format, branch naming, where tests/docs/ADRs go, how to record handoff notes (docs/contributor/HANDOFF.md).
NOT IN SCOPE: CONTRIBUTING.md (Slice 008).
ACCEPTANCE:
- [ ] AGENTS.md is actionable and under ~2 pages.
- [ ] Every blueprint governance rule is represented.
VERIFY: visual review.
COMMIT: docs(agents): add AGENTS.md
````

### Slice 008 — Community and policy files

````text
EXECUTE SLICE 008 — Contributing, conduct, security policy   [Phase 0 | Needs: 007]
GOAL: Add the human-facing contribution and policy files.
INSTRUCTIONS:
1. Create CONTRIBUTING.md: setup pointers, slice/issue workflow, PR size expectations, test expectations, review checklist, DCO or CLA decision placeholder.
2. Document conventional commit types and scopes (charter, repo, build, ci, domain, playback, mpv, ui, android, windows, macos, linux, catalog, security, release) with examples.
3. Create CODE_OF_CONDUCT.md based on a recognized standard (e.g., Contributor Covenant) with a contact placeholder.
4. Create SECURITY.md: supported versions placeholder, private reporting channel placeholder, response-time goals, scope (malicious media, subtitles, playlists, URLs, updates).
5. Create THIRD_PARTY_NOTICES.md stub with table headers and a note that it is generated/maintained per Slice 150.
6. Add PR and issue template stubs (full templates come in Slice 156).
NOT IN SCOPE: final license text, real contact addresses.
ACCEPTANCE:
- [ ] Files exist, are concise and cross-linked.
- [ ] No fabricated contact details.
VERIFY: link check; `git diff --stat`.
COMMIT: docs(community): add contributing, conduct, security policy
````

### Slice 009 — CMake baseline

````text
EXECUTE SLICE 009 — CMake baseline   [Phase 0 | Needs: 006]
GOAL: A minimal, warning-clean, cross-platform CMake project that builds on at least one host.
INSTRUCTIONS:
1. Add top-level CMakeLists.txt: `cmake_minimum_required`, project(), C++20 required (`CMAKE_CXX_STANDARD 20`, extensions OFF), `CMAKE_EXPORT_COMPILE_COMMANDS ON`.
2. Add options: AURORA_BUILD_TESTS (default ON), AURORA_ENABLE_ANDROID/ENABLE_RUST (default OFF), AURORA_WARNINGS_AS_ERRORS (default OFF locally, ON in CI later).
3. Add a cmake/CompilerWarnings.cmake module with strict warnings for MSVC, GCC, Clang (no blanket suppressions).
4. Add one minimal library target (`aurora_core`) and one executable that prints the version string pulled from a single VERSION file.
5. Add a test target registered with CTest and one trivial passing test using the chosen framework (record the choice and reason in an ADR if not yet decided: Qt Test, GoogleTest, or Catch2 — pick ONE).
6. Document the exact configure/build/test commands in README.md and verify them.
NOT IN SCOPE: Qt, libmpv, presets (Slice 010), platform code.
ACCEPTANCE:
- [ ] Configure, build, and ctest succeed on at least one host with documented commands.
- [ ] Zero new warnings.
VERIFY: `cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build --output-on-failure`
COMMIT: build(cmake): add baseline project and trivial test
````

### Slice 010 — Presets, toolchains, and dependency pinning policy

````text
EXECUTE SLICE 010 — Presets & dependency pinning policy   [Phase 0 | Needs: 009]
GOAL: Make builds reproducible by policy before any real dependency arrives.
INSTRUCTIONS:
1. Add CMakePresets.json with configure/build/test presets: dev-debug, dev-release, ci-linux, ci-windows, ci-macos (stubs for android later), all using Ninja where available.
2. Decide and document the dependency manager (vcpkg manifest mode, Conan, or pinned prebuilt tarballs) in an ADR, with alternatives and per-platform implications (especially Android and libmpv).
3. Create docs/contributor/DEPENDENCIES.md: pin by exact version + hash; forbid floating branches/`latest`; require license entry per dependency; define the upgrade procedure.
4. Add a tools/scripts/check-pins script (Python) that fails if a dependency file contains unpinned versions; wire it as a CTest/CI-ready command.
5. Add a toolchain-version table (CMake, compiler, Qt, NDK, Xcode) marked "tested" vs "unverified".
NOT IN SCOPE: adding Qt/libmpv themselves.
ACCEPTANCE:
- [ ] Presets configure on the host.
- [ ] Unpinned dependency detection works and is documented.
VERIFY: `cmake --preset dev-debug && cmake --build --preset dev-debug`; `python tools/scripts/check-pins.py`
COMMIT: build(presets): add presets and dependency pinning policy
````

### Slice 011 — Formatting and static analysis baseline

````text
EXECUTE SLICE 011 — Formatting & static analysis   [Phase 0 | Needs: 009]
GOAL: One-command formatting and lint checks, CI-ready.
INSTRUCTIONS:
1. Add .clang-format (pick a base style, set column limit, include ordering) and format all existing C++ files.
2. Add .clang-tidy with a curated baseline (bugprone-*, performance-*, modernize-*, cppcoreguidelines-* subset); document each disabled check and why.
3. Add qmlformat/qmllint configuration and a placeholder QML file to prove the commands run (skip gracefully if Qt not yet installed, but document it).
4. Add rustfmt/clippy config stubs guarded so they run only when a Rust workspace exists.
5. Add tools/scripts/format-check and lint scripts (Bash + PowerShell) that return non-zero on violation, plus `.editorconfig`.
6. Add a pre-commit configuration (optional for contributors) mirroring the same checks.
NOT IN SCOPE: fixing legacy warnings in third-party code; CI wiring (Slice 012).
ACCEPTANCE:
- [ ] Configs are checked in; commands are documented; failures exit non-zero.
VERIFY: `tools/scripts/format-check.sh`; `clang-tidy -p build src/**/*.cpp`
COMMIT: chore(lint): add formatting and static-analysis baseline
````

### Slice 012 — Initial CI

````text
EXECUTE SLICE 012 — Initial CI build   [Phase 0 | Needs: 010, 011]
GOAL: CI that fails loudly on one desktop host; matrix expansion comes later.
INSTRUCTIONS:
1. Add .github/workflows/ci.yml triggering on pull_request and push to main.
2. Jobs: checkout, install toolchain with pinned versions, configure via preset, build, ctest, format-check, lint-check, check-pins.
3. Upload build/test logs and CTest XML as artifacts on every run (including failure).
4. Ensure no `continue-on-error`, no `|| true`, and no silently-skipped steps; add a final job that fails if any required job was skipped.
5. Add caching only for dependency downloads keyed by pin hash (no stale-cache risk for build outputs).
6. Pin third-party GitHub Actions by commit SHA and document the policy. Add a CI status badge to README.
NOT IN SCOPE: multi-OS matrix, packaging, sanitizers, Android.
ACCEPTANCE:
- [ ] Workflow runs on PRs and main and fails on any step failure.
- [ ] Logs are retrievable as artifacts.
VERIFY: push a branch with a deliberately failing test, confirm red, then revert; link the green run.
COMMIT: ci(build): add initial single-host CI
````

> **Phase 0 Gate:** CI green · charter/architecture/ADRs/AGENTS.md merged · presets + pin check working.

---

## Phase 1 — Domain contracts & application skeleton

### Slice 013 — Error and result model

````text
EXECUTE SLICE 013 — Typed error/result model   [Phase 1 | Needs: 009]
GOAL: A uniform error vocabulary with user-safe messages separate from diagnostics.
INSTRUCTIONS:
1. Create src/domain/errors/ with `ErrorCategory` (File, Playback, Platform, Persistence, Configuration, Network, Internal) and stable `ErrorCode` enums per category.
2. Implement `Result<T, Error>` (or adopt `std::expected` if the toolchain supports it, with a shim) including map/and_then helpers and no exceptions across module boundaries.
3. Each `Error` carries: code, user-safe message key (translatable, no paths), diagnostic detail (redactable), optional cause chain, and a `retryable` flag.
4. Provide a path/URL redaction helper that is used by default when diagnostics are formatted; raw values require an explicit opt-in flag.
5. Add unit tests for error mapping, cause chaining, retryable semantics, and proof that default formatting never contains raw paths/URLs.
6. Document the error taxonomy in docs/architecture/ERRORS.md.
NOT IN SCOPE: logging backend (Slice 014), UI error presentation (Slice 056).
ACCEPTANCE:
- [ ] Tests cover mapping and redaction; no raw sensitive path in default output.
- [ ] No Qt or libmpv includes in the module.
VERIFY: `ctest --preset dev-debug -R errors`
COMMIT: feat(domain): add typed error and result model
````

### Slice 014 — Logger interface

````text
EXECUTE SLICE 014 — Logger interface & null/test sinks   [Phase 1 | Needs: 013]
GOAL: A logging abstraction that every module uses, so later redaction work (Slice 130) has one choke point.
INSTRUCTIONS:
1. Define `ILogger` with levels (trace, debug, info, warn, error), category tags, and structured key/value fields.
2. Implement NullLogger, InMemoryLogger (for tests), and a console sink; no file output yet.
3. Make sensitive fields a distinct type (`Sensitive<T>`) that formats as `<redacted>` unless explicitly unwrapped.
4. Provide macros/helpers that avoid evaluating arguments when the level is disabled.
5. Add tests: level filtering, structured fields, Sensitive<T> never leaks via operator<< or formatting.
6. Document logging rules in docs/contributor/LOGGING.md (no raw paths/URLs/credentials; no PII).
NOT IN SCOPE: file rotation, diagnostic export, redaction engine (Slice 130).
ACCEPTANCE:
- [ ] Domain code can log without depending on Qt.
- [ ] Sensitive<T> leak tests pass.
VERIFY: `ctest --preset dev-debug -R logger`
COMMIT: feat(domain): add logger interface with sensitive-field type
````

### Slice 015 — Media item and metadata models

````text
EXECUTE SLICE 015 — MediaItem & MediaMetadata   [Phase 1 | Needs: 013]
GOAL: Immutable, validated value types describing media independent of any engine or UI.
INSTRUCTIONS:
1. Define `MediaLocator` as a tagged union: LocalPath, ContentUri (Android), NetworkUrl; never store a content URI as a filesystem path.
2. Define `MediaItem` (stable id, locator, display title, optional duration) with value semantics and equality.
3. Define `MediaMetadata` (title, artist, album, year, container, duration, stream summary, chapters placeholder) with all fields optional and Unicode-safe (UTF-8).
4. Provide validation factories returning Result<> (reject empty locators, embedded NULs, negative duration).
5. Add property-style tests for invariants plus Unicode, very long strings, and empty-metadata cases.
6. Keep the module free of Qt, libmpv, and platform headers; document in code comments why.
NOT IN SCOPE: metadata extraction (Slice 086), persistence.
ACCEPTANCE:
- [ ] Models independent of Qt UI and libmpv; invariants tested.
VERIFY: `ctest --preset dev-debug -R media_item`; `grep -rn "mpv/" src/domain` returns nothing.
COMMIT: feat(domain): add MediaItem and MediaMetadata models
````

### Slice 016 — Playback state, position, track, and capability models

````text
EXECUTE SLICE 016 — Playback models   [Phase 1 | Needs: 015]
GOAL: The vocabulary the engine, state machine, and UI share.
INSTRUCTIONS:
1. Define `PlaybackState` enum (Idle, Loading, Playing, Paused, Buffering, Ended, Error) — the enum only; transitions come in Slice 022.
2. Define `PlaybackPosition` supporting unknown duration (live/streams) with explicit `std::optional` semantics; provide safe ratio helpers that never divide by zero.
3. Define `TrackInfo` (id, kind audio/video/subtitle, language, title, codec, default/forced flags, external flag) with safe display-string helpers.
4. Define `PlaybackError` wrapping the Slice 013 error type with media-item context.
5. Define `PlaybackCapabilities` flags (seek, speed, frame-step, hw-decode, audio-device-select, subtitle-delay, equalizer, video-adjust, etc.) so UI can disable what the engine cannot do.
6. Add tests for invariants, unknown-duration handling, and capability-flag combinations.
NOT IN SCOPE: engine interface (Slice 019), queue.
ACCEPTANCE:
- [ ] No Qt/libmpv dependency; tests cover unknown duration and zero-length media.
VERIFY: `ctest --preset dev-debug -R playback_models`
COMMIT: feat(domain): add playback state, position, track, capability models
````

### Slice 017 — Queue model

````text
EXECUTE SLICE 017 — Playback queue   [Phase 1 | Needs: 015]
GOAL: A deterministic, engine-independent queue with repeat and shuffle.
INSTRUCTIONS:
1. Implement `PlaybackQueue`: ordered items, stable per-entry ids (duplicates allowed), current index, add/insert/remove/move/clear.
2. Implement repeat modes (Off, One, All) and `next()/previous()` with explicit boundary behavior.
3. Implement shuffle with an injectable seeded RNG; shuffle must be a permutation view that preserves the "played history" so `previous()` is sane.
4. Define behavior when removing the current item (advance or stop) and document it as a table.
5. Emit change notifications through a plain observer interface (no Qt signals in the domain).
6. Write deterministic tests: empty queue, single item, boundaries, each repeat mode, seeded shuffle reproducibility, remove-current, move-while-playing.
NOT IN SCOPE: engine wiring (Slice 041), UI list (Slice 060), serialization (Slice 018).
ACCEPTANCE:
- [ ] Tests are deterministic and cover all listed cases.
VERIFY: `ctest --preset dev-debug -R queue`
COMMIT: feat(domain): add playback queue with repeat and seeded shuffle
````

### Slice 018 — Playlist serialization model

````text
EXECUTE SLICE 018 — Playlist model & serialization   [Phase 1 | Needs: 017]
GOAL: A versioned, safe in-memory and JSON representation of playlists.
INSTRUCTIONS:
1. Define `Playlist` (id, name, ordered entries, created/modified timestamps) distinct from the live queue.
2. Define a versioned JSON schema (`schemaVersion`) for export/import; unknown future versions are rejected with a clear error, unknown fields tolerated.
3. Implement serialize/deserialize with strict validation: max entry count, max string lengths, reject embedded NULs and path-traversal forms where locators are relative.
4. Make locators portable: store `MediaLocator` kind explicitly, never assume paths.
5. Add round-trip tests, malformed-JSON tests, oversize tests, and Unicode path tests.
6. Add a seed corpus directory (tests/fixtures/playlists/) of malformed inputs for the later fuzz slice.
NOT IN SCOPE: M3U import/export (Slice 059), database storage (Slice 094).
ACCEPTANCE:
- [ ] Round-trip and malformed-input tests pass; limits enforced.
VERIFY: `ctest --preset dev-debug -R playlist`
COMMIT: feat(domain): add versioned playlist serialization
````

### Slice 019 — PlaybackEngine interface

````text
EXECUTE SLICE 019 — PlaybackEngine interface   [Phase 1 | Needs: 016]
GOAL: A stable, mockable engine contract with no libmpv types.
INSTRUCTIONS:
1. Define `IPlaybackEngine`: load(MediaLocator, options), play, pause, stop, seek(absolute/relative, exactness), setVolume, setMute, setSpeed, track selection, external-subtitle add, delays, property get/set (typed), shutdown.
2. Define the event model as a closed variant (StateChanged, PositionChanged, DurationChanged, TracksChanged, EndOfFile, Error, PropertyChanged, BufferingChanged) delivered through a subscription interface.
3. Define an explicit thread/lifetime contract in header docs: which thread calls what, whether events are marshalled, what happens to calls after shutdown (defined error, never UB).
4. Add `capabilities()` returning PlaybackCapabilities so UI can reflect what is supported.
5. Make all methods return Result<> or are asynchronous with a completion callback — pick one and document why.
6. Write docs/architecture/ENGINE_CONTRACT.md including a behavior table for each call in each state.
NOT IN SCOPE: any implementation, mock (Slice 020), mpv.
ACCEPTANCE:
- [ ] Interface compiles with zero libmpv/Qt headers and is mockable.
- [ ] Threading/lifetime contract is documented.
VERIFY: `cmake --build --preset dev-debug`; `grep -rn "mpv" src/playback/interface` returns nothing.
COMMIT: feat(playback): define PlaybackEngine interface and contract
````

### Slice 020 — Mock engine and contract test suite

````text
EXECUTE SLICE 020 — MockEngine & engine contract tests   [Phase 1 | Needs: 019]
GOAL: A reusable test suite every engine implementation (including mpv) must pass.
INSTRUCTIONS:
1. Implement `MockEngine` (deterministic, scriptable timeline, injectable failures and latencies) in tests/ support code.
2. Write a parameterized `EngineContractTests` suite that takes an engine factory and verifies the Slice 019 behavior table (calls in each state, post-shutdown calls, idempotency, event ordering).
3. Run the suite against MockEngine now; design the suite so the mpv adapter plugs in at Slice 031 without edits.
4. Add fault-injection hooks: load failure, mid-play error, event flood, out-of-order event, slow shutdown.
5. Add a test clock abstraction so time-based behavior is deterministic (no sleeps in tests).
6. Document how to add an engine to the contract suite in docs/contributor/TESTING.md.
NOT IN SCOPE: mpv, real media.
ACCEPTANCE:
- [ ] Contract suite passes for MockEngine and has zero sleep-based waits.
VERIFY: `ctest --preset dev-debug -R engine_contract`
COMMIT: test(playback): add MockEngine and engine contract suite
````

### Slice 021 — Application service interfaces

````text
EXECUTE SLICE 021 — Application service interfaces   [Phase 1 | Needs: 016, 017, 019]
GOAL: Define the use-case boundary the UI talks to.
INSTRUCTIONS:
1. Define `IPlaybackService` (open, play/pause/stop, seek, queue ops, track ops) exposing domain types and async results — never engine types.
2. Define `IRecentMediaStore`, `ISettingsStore`, `IPlaylistStore`, and `IFileOpener` (platform file-open abstraction returning MediaLocators).
3. Define `IClock`, `IIdGenerator`, and `IPlatformInfo` for testability and capability queries.
4. Document dependency direction: application depends on interfaces; implementations are injected; domain depends on nothing.
5. Provide in-memory fakes for each interface for unit tests.
6. Add a compile-time include-check test proving application headers do not include engine/Qt-UI headers.
NOT IN SCOPE: real implementations, DI container (Slice 026).
ACCEPTANCE:
- [ ] Dependency direction enforced by a check; fakes exist.
VERIFY: `ctest --preset dev-debug -R app_interfaces`
COMMIT: feat(app): define application service interfaces and fakes
````

### Slice 022 — Playback state machine

````text
EXECUTE SLICE 022 — Playback state machine   [Phase 1 | Needs: 016]
GOAL: A pure, exhaustively-tested transition function.
INSTRUCTIONS:
1. Implement `PlaybackStateMachine` as a pure function `(State, Event) -> Result<Transition>` with no I/O.
2. Define events (LoadRequested, Loaded, PlayRequested, PauseRequested, BufferingStarted/Ended, EndReached, ErrorRaised, StopRequested, Reset).
3. Encode the full transition table as data; invalid transitions return a typed error and never throw or change state.
4. Define Error-state recovery rules (only Load/Reset leave Error) and Ended-state rules (replay vs next).
5. Generate a table-driven test that enumerates every (state × event) pair, asserting the expected result.
6. Export the table as docs/architecture/PLAYBACK_STATES.md (generated by a script so docs and code cannot drift).
NOT IN SCOPE: engine integration (Slice 035).
ACCEPTANCE:
- [ ] Every state/event pair is tested; invalid transitions rejected gracefully.
VERIFY: `ctest --preset dev-debug -R state_machine`
COMMIT: feat(domain): add playback state machine with exhaustive tests
````

### Slice 023 — Threading and dispatch model

````text
EXECUTE SLICE 023 — Threading & dispatch model   [Phase 1 | Needs: 021, 022]
GOAL: Settle which thread owns what before concurrency bugs get baked in.
INSTRUCTIONS:
1. Write docs/architecture/THREADING.md with a ownership table: UI thread, application thread (if separate), engine/mpv-event thread, DB thread/pool, worker pool.
2. Implement `IExecutor`/`IDispatcher` abstractions (post-to-thread, post-delayed, serial queue) with a Qt-backed and a test (manual-pump) implementation.
3. Define rules: no blocking calls on the UI thread, no engine calls from arbitrary threads, all cross-thread data is immutable or message-passed.
4. Implement a thread-affinity assertion helper (debug-only) usable in adapters and services.
5. Add TSAN-friendly tests that exercise cross-thread event delivery with the manual executor.
6. Update ENGINE_CONTRACT.md to reference these rules.
NOT IN SCOPE: libmpv event loop (Slice 032).
ACCEPTANCE:
- [ ] Ownership documented; affinity assertions trigger in a negative test.
VERIFY: `ctest --preset dev-debug -R dispatch`
COMMIT: feat(app): add dispatcher abstractions and threading rules
````

### Slice 024 — Settings model

````text
EXECUTE SLICE 024 — Settings model   [Phase 1 | Needs: 013]
GOAL: Typed, validated, versioned settings with safe fallbacks.
INSTRUCTIONS:
1. Define typed settings by category: Playback (default volume, speed, resume threshold), UI (theme, language placeholder, reduced motion), Privacy (history on/off, network confirmation), Library (disabled by default).
2. Each setting has a default, valid range/enum, and a validator that clamps or rejects with an explicit policy.
3. Include `schemaVersion` and a migration hook (v1 only now, but test the migration plumbing with a fake v0).
4. Privacy defaults must be the most protective: no telemetry setting exists at all; network use requires confirmation; history defaults documented.
5. Provide `Settings::fromJson` that never throws and returns defaults for any invalid field, reporting which fields fell back.
6. Unit-test invalid, missing, out-of-range, wrong-type, and unknown-field cases.
NOT IN SCOPE: persistence (Slice 025), UI (Slice 057).
ACCEPTANCE:
- [ ] Invalid values fall back safely; validation tests pass.
VERIFY: `ctest --preset dev-debug -R settings_model`
COMMIT: feat(domain): add typed validated settings model
````

### Slice 025 — Settings persistence

````text
EXECUTE SLICE 025 — Settings persistence   [Phase 1 | Needs: 024, 021]
GOAL: Crash-safe settings storage with documented per-platform locations.
INSTRUCTIONS:
1. Implement `ISettingsStore` using an atomic write strategy (write temp -> fsync -> rename) with a `.bak` of the last good file.
2. Resolve the config directory per platform (Windows AppData, macOS Application Support, Linux XDG, Android app-private) via IPlatformInfo; document in docs/user/DATA_LOCATIONS.md.
3. On corrupt/unreadable settings: quarantine the bad file with a timestamp, restore defaults (or .bak), and surface a non-fatal warning event.
4. Implement a reset-to-defaults operation and a "delete all app data" operation hook (used later by privacy UI).
5. Add tests with an injected filesystem abstraction: truncated file, garbage bytes, read-only dir, concurrent write attempt, power-loss simulation (partial temp file).
6. Ensure the settings file contains no absolute user paths unless the setting inherently requires one, and note any that do.
NOT IN SCOPE: settings UI, database.
ACCEPTANCE:
- [ ] Settings survive restart; corruption recovers without crashing.
VERIFY: `ctest --preset dev-debug -R settings_store`
COMMIT: feat(app): add crash-safe settings persistence
````

### Slice 026 — Composition root

````text
EXECUTE SLICE 026 — Composition root / dependency injection   [Phase 1 | Needs: 021, 023, 025]
GOAL: One place that wires interfaces to implementations.
INSTRUCTIONS:
1. Create `AppComposition` (plain constructor injection; no service-locator singletons) that builds logger, settings store, dispatcher, platform info, and a placeholder engine (MockEngine until Slice 031).
2. Support a "test composition" that swaps in fakes with one call.
3. Define object ownership and destruction order explicitly; document shutdown order (stop playback -> persist -> release engine).
4. Add a lifecycle test: construct, run a simulated session, shutdown, assert no leaks (use ASan/LSan in CI later; add counters now).
5. Forbid global mutable state; add a CI-ready grep check for `static` singletons in src/app.
6. Document in docs/architecture/COMPOSITION.md.
NOT IN SCOPE: real engine, Qt views.
ACCEPTANCE:
- [ ] App can be composed with fakes and torn down cleanly in tests.
VERIFY: `ctest --preset dev-debug -R composition`
COMMIT: feat(app): add composition root with test wiring
````

### Slice 027 — Qt Quick application shell

````text
EXECUTE SLICE 027 — Qt Quick shell entry point   [Phase 1 | Needs: 026]
GOAL: A launching Qt Quick app with navigation scaffolding and zero business logic in QML.
INSTRUCTIONS:
1. Add apps/desktop/ with main.cpp creating QGuiApplication, QQmlApplicationEngine, and AppComposition; load a root Main.qml.
2. Add Qt6 via the pinned dependency strategy (Slice 010), using `qt_add_executable` and `qt_add_qml_module`; keep modules minimal (Quick, QuickControls2 only if justified).
3. Create navigation scaffolding (e.g., StackView) with placeholder screens: Player, Library, Settings.
4. Set organization/application names from the single identity variable; set sane default window size/min size.
5. Ensure graceful startup failure: if QML fails to load, show a clear message and exit non-zero (no silent blank window).
6. Add a QML lint check to CI scripts and a smoke test that launches offscreen (`QT_QPA_PLATFORM=offscreen`) and exits cleanly.
NOT IN SCOPE: view models (Slice 028), video (Slice 042), styling (Slice 046).
ACCEPTANCE:
- [ ] App launches on the host and shows a placeholder shell; offscreen smoke test passes.
VERIFY: `QT_QPA_PLATFORM=offscreen ctest --preset dev-debug -R shell_smoke`
COMMIT: feat(ui): add Qt Quick application shell
````

### Slice 028 — QML ↔ application bridge

````text
EXECUTE SLICE 028 — View-model bridge to QML   [Phase 1 | Needs: 027, 021]
GOAL: Narrow, typed QObject view models; QML never touches engine or domain internals.
INSTRUCTIONS:
1. Create `PlaybackViewModel` (QObject) exposing Q_PROPERTYs for state, position, duration, volume, muted, speed, error — with NOTIFY signals — and invokables for intents (play, pause, seek, ...).
2. Create `AppViewModel` for navigation/global state; register types via `QML_ELEMENT`/`qmlRegisterType` with versioned URIs.
3. Marshal all application events onto the UI thread via the dispatcher; assert in debug that property writes happen on the UI thread.
4. Bind one sample property in QML (e.g., state label) and prove it updates when MockEngine emits events.
5. Write bridge docs (docs/architecture/QML_BRIDGE.md): what may cross the boundary, naming, error handling, ownership.
6. Add a QtTest/QQuickTest that drives MockEngine and asserts QML-visible property changes without any window.
NOT IN SCOPE: real playback UI, libmpv.
ACCEPTANCE:
- [ ] UI state updates via view model; QML has no engine access (verified by include/grep check).
VERIFY: `ctest --preset dev-debug -R viewmodel`
COMMIT: feat(ui): add typed view-model bridge to QML
````

> **Phase 1 Gate:** all domain/app tests pass · Qt shell launches · contract suite green on MockEngine · no UI→engine dependency.

---

## Phase 2 — Playback backend & first playable build

### Slice 029 — Fixture generator and manifest

````text
EXECUTE SLICE 029 — Lawful test-fixture generator   [Phase 2 | Needs: 010]
GOAL: Reproducible synthetic media so no copyrighted file is ever committed.
INSTRUCTIONS:
1. Create tools/fixtures/generate.py (dev-only Python) that uses ffmpeg (lavfi sources: testsrc2, sine, smptebars) to generate a fixture set deterministically.
2. Generate at minimum: H.264+AAC MP4, VP9+Opus WebM, AV1 MKV, HEVC MKV, audio-only FLAC/MP3/Opus, a multi-audio multi-subtitle MKV, a media file with chapters, a 4K short clip, a zero-duration/corrupt-header file, and a truncated file.
3. Generate subtitle fixtures: SRT (UTF-8 and UTF-16), ASS with styling, WebVTT, and a deliberately malformed SRT.
4. Write tests/fixtures/manifest.json listing each fixture: name, generator command, SHA-256 of expected output where deterministic, codecs, duration, tracks, expected capabilities.
5. Add a `fixtures` CMake/CTest target that generates into a build-dir cache (never into the source tree) and skips dependent tests with a visible SKIP if ffmpeg is unavailable.
6. Document licensing of the fixtures (generated, no third-party content) in tests/fixtures/README.md.
NOT IN SCOPE: playback, committing any media binary.
ACCEPTANCE:
- [ ] Fixtures generate from a clean checkout; manifest validates; no binaries tracked.
VERIFY: `python tools/fixtures/generate.py --out build/fixtures && python tools/fixtures/verify.py`
COMMIT: test(fixtures): add deterministic fixture generator and manifest
````

### Slice 030 — libmpv dependency integration (desktop)

````text
EXECUTE SLICE 030 — libmpv dependency strategy   [Phase 2 | Needs: 003, 010]
GOAL: A pinned, licensed, reproducible libmpv for desktop builds.
INSTRUCTIONS:
1. Choose per-platform acquisition (pinned prebuilt, package-manager, or source build) and record it in an ADR with alternatives; pin exact version + hash; no moving branches.
2. Add `find_package`/imported-target wiring (`Aurora::mpv`) isolated so only src/playback/mpv/ links it.
3. Record the exact build flags and which FFmpeg/GPL/LGPL components the chosen build contains; update the LICENSING.md audit table and flag any GPL implications for the pending license decision.
4. Add a minimal link-test executable that calls `mpv_client_api_version()` and prints it; verify headers are located by upstream documentation, not guessed.
5. Provide per-platform setup docs (Windows DLL/lib, macOS dylib rpath, Linux pkg-config) in docs/contributor/BUILD_<PLATFORM>.md.
6. Add a CI step verifying the downloaded dependency hash before use.
NOT IN SCOPE: adapter implementation, Android libmpv (Slice 063).
ACCEPTANCE:
- [ ] Dependency not fetched from an unpinned source; link test runs on the host with documented steps.
VERIFY: `cmake --preset dev-debug && cmake --build --preset dev-debug --target mpv_link_test && ./build/mpv_link_test`
COMMIT: build(mpv): integrate pinned libmpv dependency
````

### Slice 031 — libmpv lifecycle adapter

````text
EXECUTE SLICE 031 — libmpv handle ownership & lifecycle   [Phase 2 | Needs: 020, 030]
GOAL: A RAII mpv adapter that initializes and shuts down cleanly, repeatedly.
INSTRUCTIONS:
1. Create src/playback/mpv/MpvEngine implementing IPlaybackEngine; wrap `mpv_handle*` in a move-only RAII type with `mpv_terminate_destroy` in the destructor.
2. Initialize with explicit, documented options (no config-file loading from the user's home, no scripts, no ytdl, no network by default, no terminal input) and set `idle=yes`; options are verified against the pinned mpv version's docs.
3. Translate every mpv error code into the Slice 013 error model; never leak `mpv_error_string` raw paths.
4. Enforce shutdown semantics from ENGINE_CONTRACT.md: after shutdown every call returns a defined error; shutdown is idempotent and safe if called from the destructor.
5. Plug MpvEngine into the existing EngineContractTests (Slice 020) using real fixtures; fix contract gaps found rather than weakening tests.
6. Add a repeated init/shutdown stress test (e.g., 200 cycles) run under ASan/LSan locally, and record results.
NOT IN SCOPE: event loop (Slice 032), rendering, UI.
ACCEPTANCE:
- [ ] Clean init/shutdown across repeated cycles; contract tests pass for mpv.
VERIFY: `ctest --preset dev-debug -R "engine_contract|mpv_lifecycle"`
COMMIT: feat(mpv): add libmpv lifecycle adapter
````

### Slice 032 — mpv event loop integration

````text
EXECUTE SLICE 032 — mpv event loop   [Phase 2 | Needs: 031, 023]
GOAL: Drain mpv events safely on the correct thread without busy-waiting.
INSTRUCTIONS:
1. Use `mpv_set_wakeup_callback` (callback must only signal, never call mpv API) to wake a dedicated event pump that calls `mpv_wait_event` per upstream thread rules.
2. Decide the pump placement (dedicated thread vs dispatcher-posted drain) per THREADING.md, and implement it with bounded work per wakeup to prevent starvation.
3. Implement a bounded, drop-oldest policy for high-frequency property-change events (time-pos) with coalescing; never drop state-changing events (end-file, shutdown, errors).
4. Handle `MPV_EVENT_SHUTDOWN` and handle destruction races: the pump must stop before the handle is destroyed.
5. Add tests using fault injection: event flood, shutdown during pending events, destroy while loading.
6. Run under TSan locally and record the result in the PR.
NOT IN SCOPE: mapping events to domain types (Slice 033).
ACCEPTANCE:
- [ ] No busy loops, no data races under TSan, clean shutdown with pending events.
VERIFY: `ctest --preset tsan -R mpv_events`
COMMIT: feat(mpv): add event pump with bounded coalescing
````

### Slice 033 — Map mpv events to domain events

````text
EXECUTE SLICE 033 — Event translation layer   [Phase 2 | Needs: 032]
GOAL: mpv types never leave the adapter.
INSTRUCTIONS:
1. Implement `MpvEventMapper` translating start-file, file-loaded, playback-restart, end-file (reason: eof/stop/error/redirect), property-change, log-message, and client-message into the closed domain event variant.
2. Map end-file error reasons to typed PlaybackErrors with user-safe message keys (unsupported format, not found, permission denied, network, decode failure) and redacted diagnostics.
3. Keep the mapper a pure function over a small internal POD copy of the event so it is unit-testable without a live mpv.
4. Add table-driven tests covering every mapped event and malformed/unknown events (must be ignored safely, with a debug log).
5. Add a header-leak test: a translation unit including only the public playback interface must compile without mpv headers on the include path.
6. Document the mapping table in docs/architecture/MPV_MAPPING.md.
NOT IN SCOPE: property observation (Slice 034), playback commands.
ACCEPTANCE:
- [ ] Tests cover load, state, EOF, property updates, errors; no mpv types outside src/playback/mpv.
VERIFY: `ctest --preset dev-debug -R mpv_mapper`; `grep -rn "mpv/" src --include=*.h -l | grep -v playback/mpv` returns nothing
COMMIT: feat(mpv): translate engine events to domain events
````

### Slice 034 — Property observation layer

````text
EXECUTE SLICE 034 — Observed properties   [Phase 2 | Needs: 033]
GOAL: A declarative, typed property-observation table instead of scattered string literals.
INSTRUCTIONS:
1. Define a table of observed properties (time-pos, duration, pause, core-idle, paused-for-cache, volume, mute, speed, track-list, chapter-list, eof-reached, audio-device, hwdec-current) with format, domain mapping, and coalescing policy.
2. Implement typed getters/setters that validate property names at startup against `mpv_get_property` capability (log unsupported, mark capability flags false instead of failing).
3. Convert `track-list` node trees into TrackInfo safely (bounds-check every node, handle missing keys, cap list size).
4. Derive `PlaybackCapabilities` from successfully-probed properties; expose it via capabilities().
5. Add tests with a fake property source for each type and malformed node data.
6. Ensure observation setup/teardown is paired with engine lifecycle (no observing after shutdown).
NOT IN SCOPE: command wiring, UI.
ACCEPTANCE:
- [ ] Property updates reach domain events; malformed track lists do not crash; capabilities reflect reality.
VERIFY: `ctest --preset dev-debug -R mpv_props`
COMMIT: feat(mpv): add typed property observation and capability probing
````

### Slice 035 — Load, play, pause, stop

````text
EXECUTE SLICE 035 — Media load & basic transport   [Phase 2 | Needs: 022, 034]
GOAL: Open a local file and control play/pause/stop through the application service.
INSTRUCTIONS:
1. Implement `PlaybackService::open(locator)` which validates the locator, drives the state machine (Loading -> Playing/Error), and calls the engine; reject invalid input with typed errors, never a crash.
2. Implement play/pause/toggle/stop with correct state-machine transitions and idempotent behavior (pause while paused is a no-op, not an error).
3. Use `loadfile` through the engine with explicit options; path arguments are passed as discrete argv items (never string-concatenated commands) to avoid option/command injection.
4. Guard against rapid repeated opens: later request supersedes earlier; stale events from the previous load are ignored via a load generation id.
5. Add integration tests using generated fixtures: open valid, open missing, open corrupt, open truncated, rapid reopen.
6. Report state to the PlaybackViewModel and verify UI state equals backend state in a test.
NOT IN SCOPE: seek, volume, rendering, queue.
ACCEPTANCE:
- [ ] A lawful fixture plays/pauses/stops; errors are typed; stale events ignored.
VERIFY: `ctest --preset dev-debug -R playback_transport`
COMMIT: feat(app): add media open and transport controls
````

### Slice 036 — Seek and time display

````text
EXECUTE SLICE 036 — Seek & time model   [Phase 2 | Needs: 035]
GOAL: Reliable seeking and a seek-bar model robust to unknown durations.
INSTRUCTIONS:
1. Implement absolute and relative seek with exact vs keyframe modes; clamp to [0, duration] when known, pass-through for unknown durations.
2. Implement a `SeekBarModel` exposing normalized position, current/total time strings, and `seekable` flag; all ratios are zero-safe.
3. Add scrub semantics: while dragging, suppress engine position updates from overwriting the thumb; on release, issue a single final seek (throttle intermediate seeks).
4. Handle seeking during Loading/Buffering/Ended per the state machine (queue the seek or reject — document and test).
5. Format times with hours rollover and negative-duration/NaN guards; unit-test the formatter on edge values.
6. Integration test: seek on MP4, MKV, audio-only, and a live/unknown-duration stub.
NOT IN SCOPE: UI scrubber visuals (Slice 049), chapters.
ACCEPTANCE:
- [ ] Seek works on fixtures; no divide-by-zero; scrubbing doesn't fight engine updates.
VERIFY: `ctest --preset dev-debug -R seek`
COMMIT: feat(app): add seek and seek-bar model
````

### Slice 037 — Volume, mute, speed

````text
EXECUTE SLICE 037 — Volume, mute, speed   [Phase 2 | Needs: 035, 025]
GOAL: Validated audio/speed controls kept in sync with persisted preferences.
INSTRUCTIONS:
1. Implement volume (0–100, optional soft-boost ceiling behind a setting with a clear clipping warning), mute, and speed (0.25–4.0 with discrete preset steps) with strict validation.
2. Persist volume/mute/speed defaults per Settings policy (decide per-session vs global; document and test).
3. Round-trip values: UI -> service -> engine -> property event -> UI, verifying no feedback loops (guard with echo suppression).
4. Maintain pitch-correction on speed change where the engine supports it; expose capability flags otherwise.
5. Debounce rapid slider changes; ensure the final value always wins.
6. Tests: boundary values, NaN/inf, persisted restore, mute/unmute restoring prior volume.
NOT IN SCOPE: equalizer (Slice 099), device selection (Slice 081).
ACCEPTANCE:
- [ ] Values round-trip; backend and UI stay synchronized; invalid values rejected.
VERIFY: `ctest --preset dev-debug -R audio_controls`
COMMIT: feat(app): add volume, mute, and speed controls
````

### Slice 038 — Audio and subtitle track selection

````text
EXECUTE SLICE 038 — Track enumeration & selection   [Phase 2 | Needs: 034, 035]
GOAL: Safe display and selection of audio/subtitle/video tracks.
INSTRUCTIONS:
1. Expose `tracks()` and `selectTrack(kind, id|off)` through the service; map to mpv `aid`/`sid` property sets with validation against the current track list.
2. Build display labels from language/title/codec/flags with Unicode safety, length caps, and fallback ("Track 2") when metadata is empty.
3. Implement default-selection policy: honor user language preferences (setting), forced-subtitle flag, and container defaults; document the order of precedence.
4. Handle tracks changing mid-playback (new file, stream changes): invalidate stale selections and notify UI.
5. Persist per-item track preference only when history is enabled (privacy-aware).
6. Test with the multi-track MKV fixture: switch, disable, select nonexistent id (rejected), preference fallback.
NOT IN SCOPE: external subtitles (Slice 039), subtitle styling.
ACCEPTANCE:
- [ ] Selection and fallback verified on multi-track fixture; label rendering safe.
VERIFY: `ctest --preset dev-debug -R tracks`
COMMIT: feat(app): add audio and subtitle track selection
````

### Slice 039 — External subtitle loading

````text
EXECUTE SLICE 039 — External subtitles   [Phase 2 | Needs: 038]
GOAL: Load user-selected subtitle files safely.
INSTRUCTIONS:
1. Implement `addExternalSubtitle(locator, selectNow)` using mpv's `sub-add` with discrete args; validate file size cap (e.g., 10 MB), extension allow-list (srt, ass, ssa, vtt, sub), and readability before calling the engine.
2. Detect encoding issues: pass an optional fallback codepage setting; surface a recoverable warning if the file decodes poorly rather than showing garbled text silently.
3. Mark external tracks `external=true` and show them distinctly; allow removal of external subtitle tracks.
4. Handle failures (invalid/empty/binary file) by returning a typed recoverable error and leaving the current subtitle selection unchanged.
5. Auto-discovery of sibling subtitle files is OFF by default; if added, gated behind a setting and limited to the media's own directory.
6. Test with SRT (UTF-8/UTF-16), ASS, VTT, and malformed fixtures.
NOT IN SCOPE: online subtitle search (Slice 111), styling (Slice 106).
ACCEPTANCE:
- [ ] SRT and ASS work where backend supports them; invalid input yields a recoverable message and no state corruption.
VERIFY: `ctest --preset dev-debug -R ext_subs`
COMMIT: feat(app): add external subtitle loading
````

### Slice 040 — Subtitle and audio delay

````text
EXECUTE SLICE 040 — Sub/audio delay   [Phase 2 | Needs: 039, 037]
GOAL: Independent, bounded delay adjustments with reset.
INSTRUCTIONS:
1. Implement `sub-delay` and `audio-delay` adjustments in fixed steps (e.g., 50 ms / 100 ms) with absolute bounds (e.g., ±60 s) and a reset command each.
2. Expose current delay values and bounds through the view model; show them as signed milliseconds.
3. Define persistence semantics (per-session by default; per-item only when history enabled) and test both.
4. Apply immediately while playing and also when set before playback begins (re-applied after load).
5. Validate input from UI/CLI (reject NaN, overflow) and reset on new file unless the user opted to persist.
6. Add tests for bound clamping, rapid repeated steps, reset, and reapply-after-load.
NOT IN SCOPE: keyboard bindings (Slice 052), UI controls (Slice 061).
ACCEPTANCE:
- [ ] Adjustments apply immediately, are bounded, and reset correctly.
VERIFY: `ctest --preset dev-debug -R delays`
COMMIT: feat(app): add subtitle and audio delay controls
````

### Slice 041 — Queue ↔ engine integration

````text
EXECUTE SLICE 041 — Queue integration   [Phase 2 | Needs: 017, 035]
GOAL: Next/previous, auto-advance on EOF, and repeat modes driven by the queue.
INSTRUCTIONS:
1. Connect `PlaybackQueue` to `PlaybackService`: open current item, next/previous, and auto-advance on `EndOfFile(eof)` only (not on user stop or error).
2. Implement repeat One/All/Off behavior at end-of-file, including restart-in-place for repeat-one without reloading when possible.
3. On playback error of one item, apply a documented policy (skip with notification vs stop) with a loop-guard to avoid infinite skip cycles in an all-error queue.
4. Support gapless/prefetch as a capability flag only (investigate and document; implement only if the pinned mpv supports it simply).
5. Ensure queue mutations during playback (remove current, move, clear) behave per the Slice 017 table and are covered by integration tests.
6. Tests: 3-item queue end-to-end with fixtures, repeat modes, all-error queue terminates.
NOT IN SCOPE: queue UI (Slice 060), persistence (Slice 094).
ACCEPTANCE:
- [ ] Queue unit + integration tests verify transitions; no infinite loops on error.
VERIFY: `ctest --preset dev-debug -R queue_playback`
COMMIT: feat(app): wire playback queue to engine
````

### Slice 042 — Video rendering into Qt Quick

````text
EXECUTE SLICE 042 — mpv render API in Qt Quick   [Phase 2 | Needs: 031, 028]
GOAL: Video appears inside a QML item through a supported render path.
INSTRUCTIONS:
1. Read the pinned libmpv render API docs and implement `mpv_render_context` with the OpenGL backend first; document the Qt RHI/graphics-API constraints (Qt 6 may default to non-GL backends per platform) and force/verify a compatible API on the host.
2. Implement a `QQuickFramebufferObject` (or Qt 6-appropriate equivalent) renderer: create the render context on the render thread, update via the render-update callback, and never touch mpv from the wrong thread.
3. Provide a `VideoSurface` QML type driven only by the view model; no QML access to mpv.
4. Make render-context ownership explicit: created after engine init, destroyed before `mpv_terminate_destroy`; document this ordering.
5. Handle context loss/recreate and zero-size surfaces gracefully.
6. Document platform caveats (Windows ANGLE/D3D vs GL, macOS GL deprecation, Linux Wayland/X11, Android EGL) in docs/architecture/RENDERING.md with status per platform.
NOT IN SCOPE: resize/fullscreen robustness (Slice 043), HDR (Slice 102), Vulkan/Metal backends.
ACCEPTANCE:
- [ ] Video renders on the host; document lists caveats and chosen API per platform.
VERIFY: manual: run app with fixture; `ctest -R render_smoke` (offscreen GL where available)
COMMIT: feat(ui): render libmpv video in Qt Quick
````

### Slice 043 — Render lifecycle robustness

````text
EXECUTE SLICE 043 — Render lifecycle: resize, fullscreen, shutdown   [Phase 2 | Needs: 042]
GOAL: No leaks or crashes across window lifecycle events.
INSTRUCTIONS:
1. Handle rapid resize, minimize/restore, move between monitors, and fullscreen toggle without recreating the render context unnecessarily.
2. Ensure shutdown order (stop render -> free render context -> destroy mpv) holds on window close, app quit, and engine crash paths.
3. Add a render-resource accounting counter (contexts, FBOs, textures) exposed in debug builds and assert zero at shutdown.
4. Add a stress test (scripted) toggling fullscreen/resizing 500 times during playback; run under ASan/LSan locally.
5. Handle surface loss (GPU reset, display sleep) with a recover-or-error path and a user-visible, non-modal message.
6. Document known issues per platform honestly.
NOT IN SCOPE: overlay UI (Slice 053), HiDPI details (Slice 054).
ACCEPTANCE:
- [ ] Resizing, fullscreen, and shutdown do not leak/crash; counters return to zero.
VERIFY: `ctest --preset asan -R render_stress`
COMMIT: fix(ui): harden render lifecycle across resize and shutdown
````

### Slice 044 — Headless playback integration harness

````text
EXECUTE SLICE 044 — Playback integration test harness   [Phase 2 | Needs: 029, 035, 036]
GOAL: Automated regression tests of real playback without a display.
INSTRUCTIONS:
1. Build a harness that runs MpvEngine with `vo=null`/`ao=null` (or equivalent null outputs) so CI can play fixtures without GPU/audio devices.
2. Implement a `PlaybackScenario` DSL (open, wait-for-state, seek, assert-position-within) with timeouts driven by the test clock where possible.
3. Port key scenarios: play-to-end, seek accuracy tolerance, track switching, external sub load, corrupt file, rapid reopen.
4. Record per-scenario timing data to a JSON file for later benchmark use (Slice 136).
5. Mark tests requiring real GPU/audio devices with a distinct label (`needs-hw`) so CI skips them explicitly and visibly.
6. Document flakiness policy: no retry-until-green; a flaky test is quarantined with an issue link.
NOT IN SCOPE: UI automation.
ACCEPTANCE:
- [ ] Scenarios run headless in CI; hardware-needing tests are labelled, not silently skipped.
VERIFY: `ctest --preset ci-linux -L playback --output-on-failure`
COMMIT: test(playback): add headless integration harness
````

### Slice 045 — First playable vertical slice

````text
EXECUTE SLICE 045 — First playable vertical slice   [Phase 2 | Needs: 040, 043, 044]
GOAL: A developer can clone, build, and play a fixture with working controls.
INSTRUCTIONS:
1. Build a minimal screen: open-file button (basic file dialog), video surface, play/pause, seek bar with time labels, volume slider, mute, and an inline error banner.
2. Ensure every control goes through the view model; add a lint/grep check that QML never references engine or mpv symbols.
3. Write docs/contributor/QUICKSTART.md with exact, tested commands from clean checkout to playing a generated fixture on each documented host platform.
4. Add an end-to-end smoke test script that generates a fixture, launches the app offscreen, plays 2 seconds, and exits 0.
5. Run the whole flow on a clean machine or container and paste the transcript into the PR.
6. Tag the commit `milestone/first-playable` and update README status honestly (alpha, not for end users).
NOT IN SCOPE: polish, theming, Android.
ACCEPTANCE:
- [ ] Clean checkout -> documented steps -> fixture plays with working controls; errors displayed.
VERIFY: `tools/scripts/e2e-smoke.sh`
COMMIT: feat(ui): first playable vertical slice
````

> **Phase 2 Gate:** fixture plays from clean checkout · contract + integration tests green · no mpv symbol outside `src/playback/mpv`.

---

## Phase 3 — Core user experience (desktop)

### Slice 046 — Design system tokens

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

### Slice 047 — Component primitives

````text
EXECUTE SLICE 047 — QML component library primitives   [Phase 3 | Needs: 046]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: A small, accessible, token-driven component set.
INSTRUCTIONS:
1. Build primitives: IconButton, Button, Slider (with seek and volume variants), Toggle, Menu/MenuItem, Tooltip, Banner, Toast, Dialog, ListRow.
2. Each component must define focus visuals, hover/pressed/disabled states, minimum target size, and keyboard activation (Space/Enter) from day one.
3. Add accessible role, name, and description properties (`Accessible.*`) with required-name enforcement (warn in debug when missing).
4. Source icons from a licensed icon set or originals; record each in docs/ASSETS.md; ship as SVG with a single recoloring path.
5. Create a component gallery screen (dev-only build flag) rendering every state for visual/manual review and screenshot tests.
6. Add QQuickTest cases for keyboard activation and focus traversal of each primitive.
NOT IN SCOPE: player-specific layout (Slice 048).
ACCEPTANCE:
- [ ] Every primitive has all states, keyboard operation, and accessible names; gallery builds.
VERIFY: `ctest --preset dev-debug -R qml_components`
COMMIT: feat(ui): add accessible component primitives
````

### Slice 048 — Main player layout

````text
EXECUTE SLICE 048 — Player screen layout   [Phase 3 | Needs: 047]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: A responsive player screen at all supported window sizes.
INSTRUCTIONS:
1. Compose video surface, control bar, title/status strip, and side-panel slot using anchors/layouts driven by tokens.
2. Define breakpoints (compact < 480 px, medium, expanded) and specify which controls collapse into an overflow menu at each.
3. Preserve video aspect ratio with letterboxing; add an empty state ("Open or drop a file") with real, keyboard-reachable actions.
4. Ensure no layout binding loops (enable `QML_IMPORT_TRACE`/qmllint and fix warnings) and no per-frame layout recomputation during playback.
5. Provide an audio-only presentation (cover art/placeholder, large title) when no video stream is present.
6. Add screenshot/geometry tests at three window sizes asserting controls remain visible and clickable.
NOT IN SCOPE: transport logic details (Slice 049), fullscreen overlay (Slice 053).
ACCEPTANCE:
- [ ] Controls remain usable at defined small and large sizes; no binding-loop warnings.
VERIFY: `ctest --preset dev-debug -R layout`; `qmllint ui/qml/**/*.qml`
COMMIT: feat(ui): add responsive player layout
````

### Slice 049 — Transport controls and scrubber

````text
EXECUTE SLICE 049 — Transport & scrubber   [Phase 3 | Needs: 048, 036]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: Polished, precise transport controls.
INSTRUCTIONS:
1. Implement play/pause (state-aware icon), previous/next, seek-back/forward step buttons, speed menu, and volume with mute toggle. Add a custom speed entry (validated 0.25–4.0, same bounds as the service), configurable skip-forward/back intervals (setting, default 10 s, validated range), and an exact-vs-fast (keyframe) seek toggle exposed through the existing seek request.
2. Build the scrubber: buffered-range indicator, hover time preview tooltip, chapter tick marks (when available), keyboard step seeking, and drag with throttled seeks per Slice 036.
3. Show remaining/elapsed toggle, clamp and format long durations, and display "Live" for unknown-duration media.
4. Disable controls per `PlaybackCapabilities` (e.g., speed disabled when unsupported) with an explanatory tooltip.
5. Ensure transport controls respond within the 100 ms target (measure with a timestamped UI-latency test hook).
6. Test: drag, click-to-seek, keyboard seeking, disabled states, RTL mirroring.
NOT IN SCOPE: gestures (Slice 068), chapters data (Slice 096).
ACCEPTANCE:
- [ ] All controls accessible, capability-aware, and responsive; scrubbing doesn't jitter.
VERIFY: `ctest --preset dev-debug -R transport_ui`
COMMIT: feat(ui): add transport controls and scrubber
````

### Slice 050 — File open dialog

````text
EXECUTE SLICE 050 — Open file dialog   [Phase 3 | Needs: 045]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: Native-feeling open flow with helpful feedback.
INSTRUCTIONS:
1. Implement `IFileOpener` for desktop using the Qt/native file dialog with filters (Video, Audio, Playlists, Subtitles, All files); expose the filter list from one source of truth.
2. Remember the last-used directory only when history is enabled; never store it otherwise.
3. Support multi-select; first item plays, remainder enqueue (behavior documented and configurable).
4. For unsupported or unreadable files, show a recoverable inline message naming the reason (unknown format, permission denied, missing) without exposing full paths in logs.
5. Add "Open Folder" (enqueue supported files, sorted naturally with numeric-aware sort).
6. Test with a fake opener and add one dialog-driven manual test script.
NOT IN SCOPE: drag-and-drop (Slice 051), Android SAF (Slice 065).
ACCEPTANCE:
- [ ] Supported media opens; unsupported files produce helpful feedback; logs have no raw paths.
VERIFY: `ctest --preset dev-debug -R open_file`
COMMIT: feat(ui): add file and folder open flow
````

### Slice 051 — Desktop drag and drop

````text
EXECUTE SLICE 051 — Drag & drop   [Phase 3 | Needs: 050]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: Drop files/folders to play or enqueue, safely.
INSTRUCTIONS:
1. Accept file URLs, folders, and subtitle files dropped on the window; show a clear drop-target affordance.
2. Normalize and validate dropped URLs: only `file:` scheme accepted from drops; reject others with a message (no automatic network fetch).
3. Behavior matrix (documented): single media -> play; multiple -> play first + enqueue rest; subtitle while playing -> load as external subtitle; folder -> enqueue supported files with a cap and progress.
4. Cap the number of dropped items and recursion depth; process off the UI thread with cancellation.
5. Handle symlink loops, unreadable entries, and extremely long paths without hanging.
6. Test with synthetic drop events including malformed URLs.
NOT IN SCOPE: library scanning, Android.
ACCEPTANCE:
- [ ] Drops behave per the documented matrix; hostile inputs fail safely.
VERIFY: `ctest --preset dev-debug -R dragdrop`
COMMIT: feat(ui): add drag-and-drop opening
````

### Slice 052 — Keyboard shortcuts

````text
EXECUTE SLICE 052 — Shortcuts   [Phase 3 | Needs: 049]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: A discoverable, remappable, conflict-aware shortcut system.
INSTRUCTIONS:
1. Define an `Action` registry (id, label key, default key sequences, category, enabled-predicate) as the single source for menus, tooltips, and bindings.
2. Provide defaults: Space play/pause, Left/Right seek (with Shift/Ctrl multipliers), Up/Down volume, M mute, F fullscreen, [ ] speed, N/P next/previous, S/A track cycle, Z/X sub delay, Esc exit fullscreen.
3. Ensure shortcuts are suppressed while a text field has focus, and verify Space doesn't double-trigger on focused buttons.
4. Persist user overrides; detect and block conflicting assignments with a clear message; provide reset to defaults.
5. Generate docs/user/SHORTCUTS.md from the registry so docs cannot drift.
6. Test: dispatch, conflicts, text-input suppression, remap persistence, non-US keyboard layouts (use key codes vs text where appropriate).
NOT IN SCOPE: remote-control mapping (Slice 116), preferences UI (Slice 057).
ACCEPTANCE:
- [ ] Shortcuts documented, remappable, and non-conflicting with text input.
VERIFY: `ctest --preset dev-debug -R shortcuts`
COMMIT: feat(ui): add configurable keyboard shortcuts
````

### Slice 053 — Fullscreen and overlay controls

````text
EXECUTE SLICE 053 — Fullscreen & overlay   [Phase 3 | Needs: 049, 043]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: Consistent fullscreen with an auto-hiding, keyboard-accessible overlay.
INSTRUCTIONS:
1. Implement fullscreen toggle (F, double-click, button) with proper restoration of previous geometry/screen and Esc to exit.
2. Build overlay controls with auto-hide after inactivity (configurable, default ~3 s), reveal on mouse move or any key, and never hide while the pointer is over controls or a menu is open.
3. Hide the mouse cursor with the overlay, and restore it reliably (including on focus loss).
4. Keep the overlay keyboard-accessible: Tab reveals and focuses controls; auto-hide pauses while keyboard focus is inside it.
5. Respect reduced-motion (instant fade) and ensure overlay never occludes subtitles (adjust subtitle margin via engine property).
6. Test auto-hide timing with the test clock, focus behavior, and Esc handling during dialogs.
NOT IN SCOPE: Android immersive mode (Slice 064).
ACCEPTANCE:
- [ ] Overlay is keyboard accessible and consistent; cursor/geometry restore correctly.
VERIFY: `ctest --preset dev-debug -R fullscreen`
COMMIT: feat(ui): add fullscreen and auto-hiding overlay
````

### Slice 054 — Window and display handling

````text
EXECUTE SLICE 054 — HiDPI & display handling   [Phase 3 | Needs: 053]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply. Display scale and multi-monitor checks are manual: write docs/qa/DISPLAY_MATRIX.md as a checklist the user fills in; only this PC's displays can be verified.
GOAL: Crisp rendering and stable layout across scale factors and monitor changes.
INSTRUCTIONS:
1. Verify HiDPI scale policy (Qt default fractional scaling) and ensure video surface uses physical pixels while UI uses logical units.
2. Handle monitor changes: move between monitors with different DPI/refresh rate, hot-plug, and display sleep/wake without losing playback or layout.
3. Persist and restore window size/position/maximized state safely, validating that the saved geometry is still on a connected screen.
4. Expose display refresh rate to the engine config where supported (for frame pacing) and document the limitation if not.
5. Add a manual test matrix (100%, 125%, 150%, 200%, mixed-DPI dual monitor) with pass/fail evidence in docs/qa/DISPLAY_MATRIX.md.
6. Fix blurry assets by shipping SVG or @2x resources and auditing raster usage.
NOT IN SCOPE: HDR (Slice 102).
ACCEPTANCE:
- [ ] No blur or control displacement on tested scales; saved geometry validated.
VERIFY: manual matrix + `ctest --preset dev-debug -R window_geometry`
COMMIT: feat(ui): handle HiDPI and display changes
````

### Slice 055 — Accessibility baseline

````text
EXECUTE SLICE 055 — Accessibility baseline audit & fixes   [Phase 3 | Needs: 049, 053]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply. Real screen-reader testing (Narrator/NVDA) cannot be done by the agent: write docs/qa/A11Y_AUDIT_1.md and mark screen-reader items BLOCKED until the user supplies results.
GOAL: Core controls are usable by keyboard and assistive tech.
INSTRUCTIONS:
1. Audit every core control for accessible name/role/description/state and add missing `Accessible.*` properties.
2. Define and test a logical focus order for the player screen, menus, dialogs; ensure focus is trapped in modals and restored on close.
3. Verify full keyboard operability (no mouse-only action) and visible focus indicators at all themes.
4. Implement reduced-motion and an announcement strategy for state changes (play/pause, errors) via accessible live regions where Qt supports it.
5. Run platform screen readers (NVDA/Narrator, VoiceOver, Orca) on a smoke script and record findings in docs/qa/A11Y_AUDIT_1.md with severity ratings.
6. Fix all high-severity findings in this slice; file issues for medium/low.
NOT IN SCOPE: full second-round audit (Slice 149), Android TalkBack (Slice 064+).
ACCEPTANCE:
- [ ] Audit documented; all high-severity findings fixed.
VERIFY: `ctest --preset dev-debug -R a11y`; attach audit doc.
COMMIT: feat(a11y): accessibility baseline audit and fixes
````

### Slice 056 — Feedback and error UI

````text
EXECUTE SLICE 056 — Error & feedback presentation   [Phase 3 | Needs: 013, 047]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: Understandable, recoverable errors without modal spam.
INSTRUCTIONS:
1. Map every ErrorCode to a user-safe message key, a recovery action (Retry, Choose another file, Open settings, Dismiss), and a severity.
2. Implement non-blocking inline banners and toasts as default; reserve modal dialogs for destructive confirmations only.
3. Add loading indicator with delayed appearance (e.g., > 400 ms) to avoid flicker, and cancel affordance for slow loads.
4. Deduplicate/coalesce repeated identical errors; rate-limit toasts.
5. Add an expandable "Details" area showing redacted diagnostics with a copy button (no raw paths by default).
6. Test the mapping exhaustively (every ErrorCode has a message + action) with a compile-time or unit-test check.
NOT IN SCOPE: telemetry/reporting, crash handlers.
ACCEPTANCE:
- [ ] Errors are understandable, offer recovery, and never spam modals.
VERIFY: `ctest --preset dev-debug -R error_ui`
COMMIT: feat(ui): add non-intrusive error and loading feedback
````

### Slice 057 — Preferences screen

````text
EXECUTE SLICE 057 — Preferences UI   [Phase 3 | Needs: 025, 046, 052]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: A settings UI that mirrors the validated settings model.
INSTRUCTIONS:
1. Build Preferences with sections: Playback, Appearance, Shortcuts, Privacy, Library (disabled until Phase 6), Advanced. Include: skip intervals, default seek mode, stream cache size/duration limits (validated, applied through the engine only where the capability exists), and per-file memory toggles once Slice 169 exists (hide until then).
2. Generate controls from setting metadata where practical so validation, ranges, and labels cannot drift from the model.
3. Apply changes live where safe; mark settings requiring restart explicitly.
4. Privacy section must show current data stored, with "Clear history", "Clear recent", and "Delete all app data" actions (with confirmation).
5. Add search/filter within preferences and ensure full keyboard/screen-reader operation.
6. Test: invalid input rejected with message, persistence across restart, reset section/all.
NOT IN SCOPE: library settings behavior, plugin settings.
ACCEPTANCE:
- [ ] Settings validated, persisted, and reflect current state; privacy actions work.
VERIFY: `ctest --preset dev-debug -R preferences`
COMMIT: feat(ui): add preferences screen
````

### Slice 058 — Recent media and resume

````text
EXECUTE SLICE 058 — Recent media & resume position   [Phase 3 | Needs: 025, 035]
SETUP NOTE (LOGIC): Mock-first — unit tests use MockEngine, ManualDispatcher and the test clock; no real mpv, no real media, no sleeps. Anything needing real media/Qt goes through the PlaybackScenario headless harness or is labeled needs-hw;interactive-session-only. Standing rules (Part 3A) apply.
GOAL: Privacy-aware recents with resume.
INSTRUCTIONS:
1. Implement `IRecentMediaStore` (file-backed for now; SQLite in Phase 6) storing locator, display title, last position, duration, last-opened time; cap at a configurable N.
2. Resume policy: offer resume if position is between thresholds (e.g., >5% and <95%), with a non-modal "Resume from 12:34?" prompt; default behavior is a setting.
3. History can be disabled; when disabled nothing is written and existing data can be wiped instantly.
4. Handle missing files (mark unavailable, allow removal) and avoid disk access on the UI thread when rendering lists.
5. Store locators as MediaLocator kinds; do not log or display raw full paths unless the user views details.
6. Tests: cap, dedupe, resume thresholds, clear-all, disabled history writes nothing.
NOT IN SCOPE: library watch history (Slice 092).
ACCEPTANCE:
- [ ] Recents survive restart, resume works, and clearing removes everything.
VERIFY: `ctest --preset dev-debug -R recents`
COMMIT: feat(app): add recent media with resume
````

### Slice 059 — Playlist import/export (M3U/M3U8)

````text
EXECUTE SLICE 059 — M3U import/export   [Phase 3 | Needs: 018, 058]
SETUP NOTE (LOGIC): Mock-first — unit tests use MockEngine, ManualDispatcher and the test clock; no real mpv, no real media, no sleeps. Anything needing real media/Qt goes through the PlaybackScenario headless harness or is labeled needs-hw;interactive-session-only. Standing rules (Part 3A) apply.
GOAL: Interoperable playlists with strict validation.
INSTRUCTIONS:
1. Implement M3U/M3U8 import (EXTM3U, EXTINF titles/durations, relative and absolute paths, UTF-8 and legacy encodings with BOM detection) and export with relative-path option.
2. Validate every entry: reject path traversal outside an allowed base for relative entries when the playlist source is untrusted, reject unsupported schemes, enforce max entries and line lengths.
3. Network entries are imported as NetworkUrl locators but NEVER fetched automatically; require user confirmation on first play.
4. Report per-entry import results (accepted/skipped with reason) in a non-modal summary.
5. Round-trip tests with Unicode paths, spaces, CRLF/LF, empty playlists, huge playlists, and malicious samples (`../../`, NUL, `file:///etc/passwd` style).
6. Add malformed samples to the fuzz seed corpus.
NOT IN SCOPE: PLS/XSPF (document as future), DB persistence.
ACCEPTANCE:
- [ ] Round-trip and malformed-playlist tests pass; no automatic network access.
VERIFY: `ctest --preset dev-debug -R m3u`
COMMIT: feat(app): add M3U playlist import and export
````

### Slice 060 — Queue and playlist panel

````text
EXECUTE SLICE 060 — Queue panel UI   [Phase 3 | Needs: 041, 059, 047]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: A usable on-screen queue with reorder and management.
INSTRUCTIONS:
1. Build a side-panel/bottom-sheet queue list with current-item highlight, remove, clear, drag-to-reorder, and keyboard reordering (Alt+Up/Down).
2. Use a virtualized list model backed by the domain queue via an observer-driven QAbstractListModel with granular row signals (no full resets on small changes).
3. Add shuffle/repeat toggles with clear state indicators and accessible names.
4. Support save-queue-as-playlist and load playlist into queue, using Slice 059/018.
5. Handle very long queues (10k items) without UI jank; measure scroll and insert latency.
6. Test model signals, reorder correctness, selection after removal, accessibility of list rows.
NOT IN SCOPE: library views (Slice 090).
ACCEPTANCE:
- [ ] Queue operations work by mouse and keyboard; 10k-item list stays responsive.
VERIFY: `ctest --preset dev-debug -R queue_ui`
COMMIT: feat(ui): add queue panel with reorder
````

### Slice 061 — Track, subtitle, and context menus

````text
EXECUTE SLICE 061 — Track & context menus   [Phase 3 | Needs: 038, 040, 047]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: Discoverable access to audio/subtitle/delay/speed features.
INSTRUCTIONS:
1. Build an audio-track menu, subtitle-track menu (with "Off", "Load subtitle file..."), delay adjusters with reset, and aspect/zoom controls where supported.
2. Add a video context menu (right-click / long-press) mirroring primary actions and showing the shortcut labels from the Action registry.
3. Show current selection with a clear radio/check indicator and disabled states when the stream has no alternatives.
4. Ensure menus are keyboard navigable, dismiss on Esc, and never leave the player in a stuck-overlay state.
5. Lay out for compact windows by moving less-used items into an "More" overflow.
6. Tests: selection updates engine, menu reflects tracks after file change, accessibility roles.
NOT IN SCOPE: subtitle styling (Slice 106), equalizer (Slice 099).
ACCEPTANCE:
- [ ] Menus reflect real state, are keyboard accessible, and handle tracks changing mid-playback.
VERIFY: `ctest --preset dev-debug -R menus`
COMMIT: feat(ui): add track and context menus
````

> **Phase 3 Gate:** usable desktop player · accessibility audit 1 complete · settings/recents/queue persist across restart.

---

## Phase 4 — Android (validate early and thoroughly)

### Slice 062 — Android build target

````text
EXECUTE SLICE 062 — Android build target   [Phase 4 | Needs: 045, 010]
SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply.
GOAL: A debug APK that builds reproducibly and launches the Qt shell.
INSTRUCTIONS:
1. Pin and document Qt for Android kits, NDK, SDK platform/build-tools, Gradle, AGP, and JDK versions in docs/contributor/BUILD_ANDROID.md and the toolchain table.
2. Add apps/android/ project (Gradle) with the Qt deployment settings; set minSdk/targetSdk/compileSdk with justification (minSdk chosen against Qt's supported floor).
3. Configure ABIs: arm64-v8a first; x86_64 for emulator CI; armeabi-v7a decision deferred to Slice 071 with an ADR placeholder.
4. Add CMake Android presets and a CI job that builds a debug APK and uploads it as an artifact.
5. Ensure the same domain/app code compiles unchanged (no `#ifdef __ANDROID__` in domain/app; platform differences go through adapters).
6. Verify the APK installs and launches the shell on an emulator or device; attach logcat.
NOT IN SCOPE: libmpv for Android (Slice 063), SAF, notifications.
ACCEPTANCE:
- [ ] Debug APK builds in CI or a documented host; shell launches.
VERIFY: `cmake --preset android-arm64-debug && cmake --build --preset android-arm64-debug`; `adb install` + `adb logcat`
COMMIT: build(android): add Android build target
````

### Slice 063 — libmpv on Android

````text
EXECUTE SLICE 063 — libmpv Android build & feasibility   [Phase 4 | Needs: 062, 030]
SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply. This slice is a go/no-go ADR: decide with evidence and record it.
GOAL: Prove or disprove libmpv playback on Android early, with evidence.
INSTRUCTIONS:
1. Select a build path for libmpv + FFmpeg for Android (source build via a pinned script, or a vetted prebuilt) and record flags, licenses, and ABI outputs in an ADR + LICENSING.md.
2. Build for arm64-v8a, link into the app through the same `Aurora::mpv` isolation, and run the engine contract suite on-device (instrumented test or adb-driven harness).
3. Select and verify the video output path (mediacodec/mediacodec-copy, GPU API, render API integration with Qt on Android EGL/Vulkan) and document what actually works.
4. Verify hardware decode via MediaCodec on at least one device; record the result honestly, including failures.
5. Write an Android go/no-go note in the ADR; if libmpv rendering is unworkable, document the fallback path (e.g., Media3/ExoPlayer behind PlaybackEngine) without implementing it yet.
6. Attach device model, Android version, codecs tested, and logs as evidence.
NOT IN SCOPE: UI polish, SAF, notifications.
ACCEPTANCE:
- [ ] A fixture plays with video and audio on a physical Android device, or a documented, evidence-based blocker and fallback ADR exists.
VERIFY: on-device contract test report; logcat excerpt.
COMMIT: feat(android): integrate libmpv and validate playback
````

### Slice 064 — Android shell and lifecycle

````text
EXECUTE SLICE 064 — Android shell & lifecycle   [Phase 4 | Needs: 063]
SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply.
GOAL: Touch-first shell that survives lifecycle events.
INSTRUCTIONS:
1. Implement Android lifecycle bridging (onPause/onResume/onStop/onDestroy, configuration changes) into the application layer via a platform adapter; keep Kotlin minimal.
2. Define orientation policy (auto-rotate with video-driven landscape lock option) and handle config changes without recreating the engine.
3. Define pause/resume semantics: video pauses on background by default (setting), audio policy decided in Slice 067; persist position on onStop.
4. Implement immersive fullscreen (hide system bars, edge-to-edge insets handling, display cutouts) with restore.
5. Test: background/foreground, rotate during playback, low-memory kill and restore, process death with saved state, split-screen.
6. Add TalkBack smoke checks for core controls and record findings.
NOT IN SCOPE: PiP, media notification, gestures.
ACCEPTANCE:
- [ ] App survives background/foreground and rotation without corrupting playback state.
VERIFY: instrumented/lifecycle test script + manual checklist in docs/qa/ANDROID_LIFECYCLE.md
COMMIT: feat(android): add lifecycle-aware touch shell
````

### Slice 065 — Android Storage Access Framework

````text
EXECUTE SLICE 065 — SAF & content URIs   [Phase 4 | Needs: 064, 015]
SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply.
GOAL: Reliable playback of user-selected media via content URIs.
INSTRUCTIONS:
1. Implement a Kotlin `ACTION_OPEN_DOCUMENT` / `OPEN_DOCUMENT_TREE` picker exposed to C++ via a narrow JNI interface; never treat content URIs as filesystem paths.
2. Resolve playback access via file descriptors or an engine-supported content protocol (verify mpv/ffmpeg Android support in the pinned build); document the chosen mechanism.
3. Persist URI permissions (`takePersistableUriPermission`) only when history/library is enabled; handle revoked/stale permissions gracefully with a re-pick prompt.
4. Query display name/size/mime safely through ContentResolver off the UI thread.
5. Handle cloud-backed providers (slow/unavailable): timeouts, cancellation, and clear messages.
6. Test with local storage, SD card, Downloads, and at least one cloud-backed provider; record results.
NOT IN SCOPE: folder scanning/library (Phase 6), legacy storage permissions.
ACCEPTANCE:
- [ ] Playback works for user-selected media from local and supported cloud providers; revoked URIs recover.
VERIFY: instrumented test + manual provider matrix in docs/qa/SAF_MATRIX.md
COMMIT: feat(android): add SAF picker and content-URI playback
````

### Slice 066 — Android audio focus

````text
EXECUTE SLICE 066 — Audio focus   [Phase 4 | Needs: 064]
SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply.
GOAL: Correct behavior around calls, other media, and notifications.
INSTRUCTIONS:
1. Implement `AudioFocusRequest` (Kotlin glue + JNI) for GAIN, TRANSIENT, and DUCK, handling AUDIOFOCUS_LOSS/LOSS_TRANSIENT/LOSS_TRANSIENT_CAN_DUCK/GAIN.
2. Map focus events to domain intents: loss -> pause (and remember "paused by focus"), transient loss -> pause/auto-resume only if previously playing, duck -> lower volume, regain -> restore.
3. Handle becoming-noisy (headphones unplugged) by pausing.
4. Respect user manual pause (do not auto-resume if the user paused during an interruption).
5. Document the state diagram in docs/architecture/ANDROID_AUDIO_FOCUS.md.
6. Test with phone-call simulation, another media app, navigation prompts, and Bluetooth disconnect.
NOT IN SCOPE: notification, media session (Slice 067).
ACCEPTANCE:
- [ ] Focus loss/gain transitions behave per the diagram and are tested/documented.
VERIFY: manual interruption matrix + unit tests for the focus mapper
COMMIT: feat(android): handle audio focus and becoming-noisy
````

### Slice 067 — Android media session, notification, background audio

````text
EXECUTE SLICE 067 — Media session & background playback   [Phase 4 | Needs: 066]
SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply.
GOAL: Notification controls and a defined background policy.
INSTRUCTIONS:
1. Implement a foreground service (correct `foregroundServiceType=mediaPlayback`, notification channel, permission handling for Android 13+ POST_NOTIFICATIONS) started only while playing in the background.
2. Create a `MediaSession` exposing metadata, playback state, and transport callbacks bound to application intents; support lock-screen and Bluetooth/headset media buttons.
3. Define and document policy: audio continues in background by default; video pauses (or continues audio-only) per setting; foreground service stops promptly when idle or stopped.
4. Handle service restarts, task removal, and notification swipe/stop robustly; no leaked wakelocks.
5. Measure and document battery/privacy behavior (what is shown on lock screen, what permissions are requested and why).
6. Test notification actions, lock-screen controls, headset buttons, and service shutdown.
NOT IN SCOPE: PiP (Slice 070), Android Auto/TV.
ACCEPTANCE:
- [ ] Notification controls work; policies and battery behavior documented.
VERIFY: instrumented service test + manual matrix
COMMIT: feat(android): add media session and background playback policy
````

### Slice 068 — Android gestures

````text
EXECUTE SLICE 068 — Touch gestures   [Phase 4 | Needs: 064, 049]
SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply.
GOAL: Discoverable, configurable gestures that don't break accessibility.
INSTRUCTIONS:
1. Implement horizontal drag to seek, vertical edge drags for volume (right) and brightness (left, window-level only), double-tap left/right to skip, single tap to toggle controls, long-press for 2x speed.
2. Add a gesture arbiter resolving conflicts (edge-swipe system navigation, scroll in lists, pinch-zoom) with dead zones near system gesture areas.
3. Show transient on-screen feedback for each gesture (value HUD) and make each gesture individually toggleable in settings.
4. Provide non-gesture equivalents for every action so TalkBack/Switch Access users lose nothing.
5. Add a first-run hint (skippable) and a gesture help sheet.
6. Test with scripted touch events: conflict cases, multi-touch, rotation mid-gesture.
NOT IN SCOPE: Android TV D-pad (Slice 117).
ACCEPTANCE:
- [ ] Gestures work without blocking accessibility or system navigation; all toggleable.
VERIFY: `ctest -R gesture_arbiter` + device checklist
COMMIT: feat(android): add configurable touch gestures
````

### Slice 069 — Android rendering and surface validation

````text
EXECUTE SLICE 069 — Android rendering robustness   [Phase 4 | Needs: 063, 064]
SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply.
GOAL: Stable video surface across lifecycle, rotation, and display modes.
INSTRUCTIONS:
1. Verify surface creation/destruction around background/foreground; ensure the render context detaches/reattaches without crashing or black frames.
2. Handle frame-rate matching/refresh-rate hints (`Surface.setFrameRate` on supported API levels) behind a setting.
3. Validate aspect ratio, notches/cutouts, and rotation transitions; fix letterboxing and inset errors.
4. Verify HDR/SDR behavior honestly (document unsupported cases; no HDR claims yet).
5. Add a stress script: 200 background/foreground cycles and 100 rotations during playback; capture crashes/ANRs.
6. Record per-device results (model, API, GPU) in docs/qa/ANDROID_RENDER_MATRIX.md.
NOT IN SCOPE: PiP, filters.
ACCEPTANCE:
- [ ] Stress script completes without crash/ANR; matrix recorded.
VERIFY: `tools/scripts/android-stress.sh` + logcat summary
COMMIT: fix(android): stabilize video surface lifecycle
````

### Slice 070 — Android picture-in-picture

````text
EXECUTE SLICE 070 — Android PiP   [Phase 4 | Needs: 067, 069]
SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply.
GOAL: PiP with correct lifecycle and graceful fallback.
INSTRUCTIONS:
1. Implement PiP entry (`enterPictureInPictureMode`) on supported API levels with correct aspect-ratio params and remote actions (play/pause, next/previous).
2. Treat PiP as a lifecycle state: hide UI chrome, keep playback running, handle `onPictureInPictureModeChanged`, and keep the media session in sync.
3. Auto-enter on home-gesture when playing video (setting, default per policy decision) and exit cleanly on close/expand with return-to-app.
4. Fall back gracefully on devices/APIs without PiP: hide the control and document behavior.
5. Handle PiP window close vs. stop (distinguish dismiss from expand) to avoid orphaned playback.
6. Test entry/exit/return, rotation, notification interplay, and low-memory behavior.
NOT IN SCOPE: Desktop PiP.
ACCEPTANCE:
- [ ] PiP entry/exit/return paths tested on supported API levels; fallback works elsewhere.
VERIFY: device matrix in docs/qa/ANDROID_PIP.md
COMMIT: feat(android): add picture-in-picture
````

### Slice 071 — Android performance and ABI policy

````text
EXECUTE SLICE 071 — Android profiling & ABI policy   [Phase 4 | Needs: 069]
SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply.
GOAL: Measure first, then decide ABI and size policy.
INSTRUCTIONS:
1. Profile cold start, time-to-first-frame, memory (PSS), CPU, and battery drain on at least one physical ARM64 device for 1080p H.264 and 4K HEVC/AV1 where supported.
2. Compare hardware (MediaCodec) vs software decode on the same fixtures; record dropped frames and thermal behavior over a 30-minute run.
3. Measure APK/AAB size by ABI and strip/debug-symbol options; evaluate R8/resource shrinking effects on the Kotlin glue.
4. Decide armeabi-v7a/x86 packaging with an ADR based on measured need and size cost.
5. Produce a benchmark report: device, Android version, build id, media, settings, results, and caveats.
6. File prioritized perf issues; do not optimize speculatively in this slice.
NOT IN SCOPE: optimization changes (Slice 138+), Play Store listing.
ACCEPTANCE:
- [ ] Benchmark report is complete and reproducible; ABI policy recorded in an ADR.
VERIFY: `tools/benchmarks/android/run.sh` output attached
COMMIT: docs(android): add performance report and ABI policy
````

### Slice 072 — Android intents and sharing

````text
EXECUTE SLICE 072 — Open-with, share, and deep intents   [Phase 4 | Needs: 065]
SETUP NOTE (ANDROID): Requires the Android SDK/NDK/JDK and a pinned Qt for Android kit; run the prerequisite check first and STOP if missing (installing is a separate, user-approved large download). The agent can build APKs and run unit tests. On-device checks need a physical ARM64 device with USB debugging; the user runs the checklist from docs/qa/ and device-dependent acceptance items stay BLOCKED until adb logcat/screenshots are supplied. Add an Android CI job only after a local debug APK builds. Standing rules (Part 3A) apply.
GOAL: Open media from other apps safely.
INSTRUCTIONS:
1. Register intent filters for `ACTION_VIEW` (video/*, audio/*, playlists) and `ACTION_SEND`; restrict `https` handling and do not claim broad schemes unnecessarily.
2. Validate and sanitize incoming intent data/extras; treat all intent content as untrusted (no arbitrary command/option passthrough).
3. Handle transient URI read grants correctly and avoid persisting them unless the user opts in.
4. Route intents into the same open flow as desktop (`IFileOpener`/PlaybackService), handling onNewIntent when the app is already running.
5. Respect exported-component security (`android:exported`, no unprotected internal components); run Android lint security checks.
6. Test with a file manager, browser download, and share sheet; add a malformed-intent test.
NOT IN SCOPE: Android Auto, app links verification.
ACCEPTANCE:
- [ ] External open works; malformed intents are rejected safely; lint security clean.
VERIFY: `./gradlew lint` + adb intent test script
COMMIT: feat(android): handle external open and share intents
````

> **Phase 4 Gate:** playback on a physical device · survives lifecycle/rotation stress · SAF + audio focus + notification verified.

---

## Phase 5 — Desktop platform integration

### Slice 073 — Windows packaging

````text
EXECUTE SLICE 073 — Windows packaging & installer   [Phase 5 | Needs: 045]
SETUP NOTE (WINDOWS): Windows packaging is tested on this PC and, if available, in a clean VM; verify the deployment tool name in the installed Qt (windeployqt) rather than assuming it. Code signing needs certificates that do not exist yet: dry-run with throwaway test certificates only, never real secrets. Standing rules (Part 3A) apply.
GOAL: An installable, cleanly removable Windows build.
INSTRUCTIONS:
1. Deploy Qt and runtime dependencies with `windeployqt` (or CMake deploy API) into a reproducible staging directory; include only needed plugins/DLLs and the libmpv/FFmpeg DLLs with their notices.
2. Choose installer technology (MSIX vs WiX/MSI vs NSIS/Inno) via ADR with tradeoffs for silent install, per-user vs per-machine, upgrade, and signing.
3. Implement installer: Start Menu shortcut, uninstaller, per-user install by default (no admin required) unless justified, clean registry usage.
4. Bundle THIRD_PARTY_NOTICES and licenses; verify the VC++ runtime strategy (static vs redistributable).
5. Add a CI job producing an unsigned installer artifact; define the portable-zip build as a separate artifact.
6. Clean-machine test (fresh VM): install, launch, play a fixture, uninstall, confirm no leftovers beyond declared user data.
NOT IN SCOPE: signing (Slice 152), file associations (Slice 074).
ACCEPTANCE:
- [ ] Installer installs, launches, plays media, and uninstalls cleanly; notices included.
VERIFY: clean-VM transcript in docs/qa/WINDOWS_INSTALL.md
COMMIT: feat(windows): add installer and runtime deployment
````

### Slice 074 — Windows integration

````text
EXECUTE SLICE 074 — Windows file associations & shell integration   [Phase 5 | Needs: 073]
SETUP NOTE (WINDOWS): Windows packaging is tested on this PC and, if available, in a clean VM; verify the deployment tool name in the installed Qt (windeployqt) rather than assuming it. Code signing needs certificates that do not exist yet: dry-run with throwaway test certificates only, never real secrets. Standing rules (Part 3A) apply.
GOAL: Open-with and default-app registration done the modern, non-hijacking way.
INSTRUCTIONS:
1. Register ProgIDs and "Open with" entries for supported extensions without forcibly taking default status; direct the user to Windows Default Apps settings for opt-in (Windows blocks silent default changes).
2. Add jump-list "Recent" integration only when history is enabled; clear it when history is cleared.
3. Integrate System Media Transport Controls (SMTC) for media keys and overlay metadata (can be deferred to Slice 082 if scoped there; stub the adapter here).
4. Handle long paths, UNC paths, and non-ASCII paths end-to-end (CLI -> engine) with tests.
5. Prevent display sleep while video plays (SetThreadExecutionState) and release it on pause/stop (see Slice 083).
6. Test registration and clean unregistration on uninstall.
NOT IN SCOPE: autoplay/shell extensions that run code in Explorer.
ACCEPTANCE:
- [ ] Open-with works, unregisters cleanly, and handles Unicode/long/UNC paths.
VERIFY: `ctest -R win_paths` + clean-VM checklist
COMMIT: feat(windows): add file associations and shell integration
````

### Slice 075 — macOS app bundle

````text
EXECUTE SLICE 075 — macOS bundle   [Phase 5 | Needs: 045]
SETUP NOTE (MACOS): No Mac is available here. macOS builds can only be validated on a GitHub macOS runner; Gatekeeper, notarization and security-scoped bookmark behavior are BLOCKED until Mac access exists. Do not mark macOS items MET from another OS. Standing rules (Part 3A) apply.
GOAL: A correct .app bundle with native conventions.
INSTRUCTIONS:
1. Produce an app bundle via CMake/`macdeployqt` with correct Info.plist (bundle ID from identity variable, document types/UTIs, minimum macOS), icons, and hardened-runtime entitlements (minimal set).
2. Bundle libmpv/FFmpeg dylibs with rewritten install names/rpaths; verify with `otool -L` that nothing references absolute build paths.
3. Implement open-file behavior (Finder double-click, drag onto Dock icon, `QFileOpenEvent`) routed through the standard open flow.
4. Add the native menu bar integration (app menu, File/Playback/View/Window/Help) using the Action registry; standard shortcuts (Cmd).
5. Create a universal (arm64+x86_64) or per-arch build decision in an ADR.
6. Document the notarization plan (execution deferred to Slice 152); verify Gatekeeper behavior on a clean Mac.
NOT IN SCOPE: App Store sandbox, notarization execution.
ACCEPTANCE:
- [ ] Bundle launches on a clean Mac, opens files via Finder, and has no absolute dylib paths.
VERIFY: `otool -L Aurora.app/Contents/MacOS/*` + clean-Mac transcript
COMMIT: feat(macos): add app bundle and open-file handling
````

### Slice 076 — macOS bookmarks, menus, and sandbox readiness

````text
EXECUTE SLICE 076 — macOS security-scoped bookmarks   [Phase 5 | Needs: 075]
SETUP NOTE (MACOS): No Mac is available here. macOS builds can only be validated on a GitHub macOS runner; Gatekeeper, notarization and security-scoped bookmark behavior are BLOCKED until Mac access exists. Do not mark macOS items MET from another OS. Standing rules (Part 3A) apply.
GOAL: Persisted file access that survives restarts and permission changes.
INSTRUCTIONS:
1. Implement Objective-C++ glue for security-scoped bookmarks (create on user-selected file/folder, resolve on use, start/stop accessing correctly) behind `IFileOpener`/bookmark interface.
2. Handle stale and revoked bookmarks: detect, prompt for re-selection, never crash.
3. Decide sandbox posture (non-sandboxed vs sandboxed) in an ADR; if sandboxed, enumerate required entitlements and verify playback + subtitles + network opt-in under it.
4. Integrate Now Playing/media keys hook points (full implementation in Slice 082).
5. Keep Objective-C++ surface small, ARC-correct, and separated in src/platform/macos.
6. Tests: bookmark create/resolve/stale, access balance (every start has a stop), restart persistence.
NOT IN SCOPE: Mac App Store submission.
ACCEPTANCE:
- [ ] Selected media reopens after restart; revoked permission handled safely.
VERIFY: manual script + `ctest -R macos_bookmarks`
COMMIT: feat(macos): add security-scoped bookmark support
````

### Slice 077 — Linux packaging baseline

````text
EXECUTE SLICE 077 — Linux packaging   [Phase 5 | Needs: 045]
SETUP NOTE (LINUX): Linux packaging is validated in CI containers only; WSL and Docker are not installed on this PC. Desktop-environment checks (X11/Wayland/portals/file associations) are BLOCKED/untested unless the user runs them and supplies results. Standing rules (Part 3A) apply.
GOAL: A maintainable first Linux packaging target with proper desktop integration.
INSTRUCTIONS:
1. Choose primary format(s) via ADR (Flatpak recommended for sandbox/runtimes; AppImage and distro packages as secondary) weighing maintenance cost, GPU/codec access, and portals.
2. Add `.desktop` file, AppStream metainfo (with accurate license and release data), icons (hicolor sizes + scalable), and MIME associations.
3. Document runtime dependencies (Qt, libmpv, FFmpeg, GPU drivers, PipeWire/PulseAudio) and codec-availability notes per format.
4. Build the package in CI from a clean container; verify `desktop-file-validate` and `appstreamcli validate` pass.
5. Test install and launch on at least two distros (e.g., Ubuntu LTS + Fedora) in clean environments, playing a fixture, on both X11 and Wayland.
6. Document known issues (HW decode availability, Wayland quirks).
NOT IN SCOPE: Flathub submission, repository hosting.
ACCEPTANCE:
- [ ] Clean environments install and launch the package; validators pass.
VERIFY: `flatpak-builder ...` / package build script + validator output
COMMIT: feat(linux): add packaging baseline and desktop integration
````

### Slice 078 — Linux portals and sandbox

````text
EXECUTE SLICE 078 — Portals & sandbox permissions   [Phase 5 | Needs: 077]
SETUP NOTE (LINUX): Linux packaging is validated in CI containers only; WSL and Docker are not installed on this PC. Desktop-environment checks (X11/Wayland/portals/file associations) are BLOCKED/untested unless the user runs them and supplies results. Standing rules (Part 3A) apply.
GOAL: File access that works inside a sandbox with minimal permissions.
INSTRUCTIONS:
1. Use the XDG desktop portal file chooser (via Qt's platform integration) so selected files are accessible without broad filesystem permission.
2. Define the minimal sandbox permission set (e.g., `--socket=wayland/x11`, `--device=dri`, audio via PipeWire/Pulse) and justify each in the manifest; avoid `--filesystem=host`.
3. Handle document-portal paths (`/run/user/.../doc/...`) correctly, including persistence of recent items and subtitle sidecar access limitations.
4. Implement a portal-based inhibit for screensaver/idle during playback (coordinate with Slice 083).
5. Test file open, drag-and-drop from file manager, and external subtitle load inside the sandbox.
6. Document sandbox limitations (e.g., sibling-file discovery) and user-facing explanations.
NOT IN SCOPE: network-share browsing.
ACCEPTANCE:
- [ ] File access works within the declared sandbox model with minimal permissions.
VERIFY: `flatpak run` smoke tests documented in docs/qa/LINUX_SANDBOX.md
COMMIT: feat(linux): support portals and sandboxed file access
````

### Slice 079 — Command line and file-association routing

````text
EXECUTE SLICE 079 — CLI arguments   [Phase 5 | Needs: 051, 045]
SETUP NOTE (LOGIC/FS): Mock-first. Use temp directories and local sockets/pipes in tests; abstract Windows named pipes vs POSIX sockets behind one interface. Standing rules (Part 3A) apply.
GOAL: Predictable, safe command-line opening.
INSTRUCTIONS:
1. Implement `aurora-player [options] <file|url ...>` using QCommandLineParser with `--help`, `--version`, `--enqueue`, `--fullscreen`, `--paused`, `--start=<time>`.
2. Validate every argument; resolve relative paths against the invoking CWD; classify as local path vs URL; unknown schemes rejected; URLs require the network-confirmation policy.
3. Never invoke a shell or build command strings from arguments; pass discrete arguments to the engine.
4. Define multi-file behavior (first plays, rest enqueued) consistent with drag-drop.
5. Document the CLI in docs/user/CLI.md and `--help` output; ensure exit codes are meaningful.
6. Tests: spaces, Unicode, relative paths, option-injection attempts (`--`, `-foo` filenames), very long args.
NOT IN SCOPE: single-instance forwarding (Slice 080).
ACCEPTANCE:
- [ ] CLI documented, arguments validated, no shell execution anywhere.
VERIFY: `ctest -R cli`
COMMIT: feat(app): add validated command-line interface
````

### Slice 080 — Single-instance behavior

````text
EXECUTE SLICE 080 — Single instance   [Phase 5 | Needs: 079]
SETUP NOTE (LOGIC/FS): Mock-first. Use temp directories and local sockets/pipes in tests; abstract Windows named pipes vs POSIX sockets behind one interface. Standing rules (Part 3A) apply.
GOAL: One running instance by default, with safe request forwarding.
INSTRUCTIONS:
1. Implement single-instance detection via a named local socket/lock (QLocalServer/QLockFile or platform equivalent) scoped per user and per profile directory.
2. Forward file-open requests (validated, size-capped, versioned message) to the running instance and raise its window; the second process exits 0.
3. Authenticate the channel to the same user (socket permissions 0600/user-only pipe ACL) to prevent other users from injecting open requests.
4. Provide `--new-instance` to opt out and use a separate profile/lock.
5. Handle stale locks after crashes, and a hung primary instance (timeout then take over safely).
6. Tests: two launches, forwarding, stale lock recovery, malformed forwarded message rejected.
NOT IN SCOPE: remote control over network.
ACCEPTANCE:
- [ ] Two launches don't create conflicting sessions unless multi-instance is explicitly selected.
VERIFY: `ctest -R single_instance`
COMMIT: feat(app): add single-instance forwarding
````

### Slice 081 — Desktop audio device handling

````text
EXECUTE SLICE 081 — Audio devices   [Phase 5 | Needs: 037]
SETUP NOTE (PLATFORM): Per-OS adapters behind interfaces. Windows behavior is tested here; Linux is built in CI with fakes; macOS is untested or BLOCKED. Never mark an item MET from a different OS. Credential Manager (109) is testable on Windows; Secret Service/Keychain are untested. Standing rules (Part 3A) apply.
GOAL: Device selection and graceful hot-unplug handling.
INSTRUCTIONS:
1. Enumerate output devices through the engine's device list property, mapping to stable device ids plus display names.
2. Implement selection, persistence of the preferred device (by stable id), and fallback to default when it's unavailable.
3. Detect device loss/changes (unplug, Bluetooth disconnect, sample-rate change) and recover: pause or switch to default per setting, with a non-modal notice.
4. Support exclusive/shared mode options only if the engine supports them; otherwise hide them.
5. Provide a "no audio device" state that doesn't block video playback.
6. Tests with a mocked device list and manual hot-unplug/Bluetooth scenarios documented in docs/qa/AUDIO_DEVICES.md.
NOT IN SCOPE: equalizer, spatial audio.
ACCEPTANCE:
- [ ] Device switch and disconnect scenarios are tested; no crash or hang on removal.
VERIFY: `ctest -R audio_devices` + manual matrix
COMMIT: feat(playback): add audio device selection and recovery
````

### Slice 082 — OS media controls

````text
EXECUTE SLICE 082 — Media keys & OS now-playing   [Phase 5 | Needs: 074, 076, 077]
SETUP NOTE (PLATFORM): Per-OS adapters behind interfaces. Windows behavior is tested here; Linux is built in CI with fakes; macOS is untested or BLOCKED. Never mark an item MET from a different OS. Credential Manager (109) is testable on Windows; Secret Service/Keychain are untested. Standing rules (Part 3A) apply.
GOAL: Hardware media keys and system overlays on every desktop OS.
INSTRUCTIONS:
1. Windows: integrate SMTC (play/pause/next/prev, metadata, position) behind `IMediaSessionAdapter`.
2. macOS: integrate `MPNowPlayingInfoCenter` + `MPRemoteCommandCenter` via small Objective-C++ glue.
3. Linux: expose an MPRIS2 D-Bus service (org.mpris.MediaPlayer2) with correct metadata and seek/position semantics; verify in sandbox.
4. Update OS state only on state change events, not on a hot loop; clear metadata on stop.
5. Respect privacy: metadata exposure toggle in settings (titles may be sensitive); default documented.
6. Tests with a fake adapter and per-OS manual checklist.
NOT IN SCOPE: Android (Slice 067), Chromecast.
ACCEPTANCE:
- [ ] Media keys and overlays work per OS; metadata toggle honored.
VERIFY: `ctest -R media_session` + OS checklists
COMMIT: feat(platform): add OS media controls integration
````

### Slice 083 — Power and screensaver inhibition

````text
EXECUTE SLICE 083 — Sleep/idle inhibition   [Phase 5 | Needs: 082]
SETUP NOTE (PLATFORM): Per-OS adapters behind interfaces. Windows behavior is tested here; Linux is built in CI with fakes; macOS is untested or BLOCKED. Never mark an item MET from a different OS. Credential Manager (109) is testable on Windows; Secret Service/Keychain are untested. Standing rules (Part 3A) apply.
GOAL: Prevent display sleep during video only, and always release.
INSTRUCTIONS:
1. Implement `IPowerInhibitor` per platform: Windows `SetThreadExecutionState`, macOS `IOPMAssertion`, Linux portal/`org.freedesktop.ScreenSaver`, Android `FLAG_KEEP_SCREEN_ON`.
2. Inhibit only while video is actively playing (not paused, not audio-only unless a setting says so); release on pause, stop, end, error, and app exit.
3. Guard against leaks: reference-count requests, release in destructors, and add a watchdog assertion in debug builds.
4. Handle failure to inhibit silently with a debug log (never block playback).
5. Add a setting to disable inhibition entirely.
6. Tests with a fake inhibitor covering all state transitions, including crash-recovery paths.
NOT IN SCOPE: battery-saver heuristics (Slice 140).
ACCEPTANCE:
- [ ] Inhibition is acquired/released correctly in every state path; no leaked assertions.
VERIFY: `ctest -R power_inhibit`
COMMIT: feat(platform): add idle/sleep inhibition during playback
````

> **Phase 5 Gate:** installable builds on Windows/macOS/Linux · CLI + single-instance verified · clean-machine tests recorded.

---

## Phase 6 — Media catalog & library

### Slice 084 — SQLite foundation

````text
EXECUTE SLICE 084 — SQLite abstraction & migrations   [Phase 6 | Needs: 023, 025]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: A safe, migratable database layer.
INSTRUCTIONS:
1. Add SQLite (pinned amalgamation or system lib per ADR) with a thin RAII wrapper: Database, Statement, Transaction; parameterized queries only (no string-built SQL).
2. Set pragmas deliberately (WAL, foreign_keys=ON, busy_timeout, synchronous level) and document each choice and its crash-safety implications.
3. Implement versioned migrations (`PRAGMA user_version` or migrations table) with up-only forward migrations, each in a transaction, and a checksum to detect tampered/edited migrations.
4. Define connection/thread policy (one writer connection, read connections in a pool; never share a connection across threads).
5. Implement backup-before-migrate and a corruption-detect/quarantine/rebuild policy (`PRAGMA integrity_check` on startup in a bounded way).
6. Tests: fresh install, each upgrade path, failed migration rollback, corrupted file recovery, concurrent read/write.
NOT IN SCOPE: the actual catalog schema (Slice 085).
ACCEPTANCE:
- [ ] Migration tests cover fresh and upgrade paths; failures roll back; corruption recovers.
VERIFY: `ctest -R sqlite`
COMMIT: feat(catalog): add SQLite layer with migrations
````

### Slice 085 — Catalog schema and repositories

````text
EXECUTE SLICE 085 — Catalog schema v1 & repositories   [Phase 6 | Needs: 084, 015]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: A normalized schema behind repository interfaces.
INSTRUCTIONS:
1. Design schema v1: media_item (locator kind/value/hash, size, mtime), metadata, library_root, watch_state, playlist, playlist_entry, bookmark, schema meta; document with an ER diagram in docs/architecture/CATALOG_SCHEMA.md.
2. Add indexes only for documented query patterns; add `EXPLAIN QUERY PLAN` tests proving index use for the main queries.
3. Implement repository interfaces (`IMediaRepository`, `IWatchStateRepository`, ...) in domain terms; SQLite implementations live in src/catalog only.
4. Store locators with their kind and avoid duplicating absolute-path strings where a root-relative path suffices (supports root relocation).
5. Enforce data-minimization: no data stored for items when history is disabled, per settings.
6. Tests: CRUD, constraints, cascade deletes, Unicode, very long strings, 100k-row insert/query timing recorded.
NOT IN SCOPE: scanner, UI.
ACCEPTANCE:
- [ ] Repositories pass CRUD/constraint tests; main queries use indexes.
VERIFY: `ctest -R catalog_repo`
COMMIT: feat(catalog): add schema v1 and repositories
````

### Slice 086 — Metadata extraction

````text
EXECUTE SLICE 086 — Safe metadata extraction   [Phase 6 | Needs: 085, 044]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: Extract and normalize metadata without trusting the file.
INSTRUCTIONS:
1. Define `IMetadataExtractor` and implement it via the engine/FFmpeg-supported interface (e.g., a separate short-lived probing handle or ffprobe-equivalent library calls); never decode full streams for metadata.
2. Normalize title, duration, stream summary (codecs/resolution/channels), chapters, and tags; cap tag counts and string sizes; sanitize control characters; handle invalid UTF-8.
3. Apply a per-file timeout and memory cap; hung or crashing probes must not take down the app (run in an isolated worker, candidate for a later out-of-process Rust/C++ worker).
4. Extract embedded cover art through a size-capped path (no unbounded image decode) — pass bytes to a safe decoder only.
5. Record extraction failures as typed errors in the catalog so files are not re-probed endlessly.
6. Tests with generated fixtures, plus malformed/truncated/huge-tag/Unicode metadata cases.
NOT IN SCOPE: online metadata lookup, thumbnails (Slice 091).
ACCEPTANCE:
- [ ] Tests cover missing, malformed, and Unicode metadata; probe timeouts enforced.
VERIFY: `ctest -R metadata`
COMMIT: feat(catalog): add safe metadata extraction
````

### Slice 087 — Opt-in library folders

````text
EXECUTE SLICE 087 — Library folder consent   [Phase 6 | Needs: 085, 057]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: The library only ever touches folders the user explicitly adds.
INSTRUCTIONS:
1. Implement `LibraryRoots`: add/remove/enable/disable folders via the platform picker (SAF tree on Android, bookmarks on macOS, portals on Linux); nothing is scanned by default.
2. Show a plain-language consent step: what will be read, what is stored, where, and how to remove it.
3. Define removal policy: removing a folder immediately cancels any running scan and deletes its catalog data (offer "keep watch history" as an explicit choice); document and test.
4. Validate roots (exists, readable, not a system directory, not nested duplicates) and handle unavailable removable media gracefully.
5. Provide a master "Library off" switch that stops all scanning, thumbnailing, and watchers.
6. Tests: add/remove, nested roots, unavailable roots, consent-required enforcement.
NOT IN SCOPE: the scanning algorithm (Slice 088).
ACCEPTANCE:
- [ ] User can add/remove folders; removal stops the scan and applies the stated data policy.
VERIFY: `ctest -R library_roots`
COMMIT: feat(catalog): add consent-gated library roots
````

### Slice 088 — Background scanner

````text
EXECUTE SLICE 088 — Cancellable background scanner   [Phase 6 | Needs: 086, 087, 023]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: A scanner that never blocks the UI and respects hard bounds.
INSTRUCTIONS:
1. Implement a scan pipeline: directory walker -> filter (extension + exclusion rules) -> probe queue -> batched DB writer; bounded queues between stages for backpressure.
2. Bound concurrency (configurable, default small), per-directory depth, symlink handling (do not follow by default), and total item caps with clear user messaging.
3. Support cooperative cancellation (stop tokens) that returns within a bounded time; resumable partial scans.
4. Report progress (counts, current stage, rate) through an observable status model, throttled to avoid UI flooding.
5. Add exclusion rules (hidden folders, patterns, `.nomedia`-style marker) and skip OS junk safely.
6. Tests with a generated large fixture tree (100k entries, deep nesting, symlink loops, unreadable dirs): assert cancellation latency, bounded memory, consistent records.
NOT IN SCOPE: change watching (Slice 089), UI (Slice 090).
ACCEPTANCE:
- [ ] Large tree scan is cancellable, bounded, and produces consistent records.
VERIFY: `ctest -R scanner`; record memory/time in the PR
COMMIT: feat(catalog): add bounded cancellable scanner
````

### Slice 089 — Incremental rescan

````text
EXECUTE SLICE 089 — Incremental scan & change detection   [Phase 6 | Needs: 088]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: Cheap rescans that stay correct through renames and deletions.
INSTRUCTIONS:
1. Detect changes using (size, mtime, optional partial-hash) fingerprints; skip unchanged files without re-probing.
2. Use platform change notifications where practical (inotify/ReadDirectoryChangesW/FSEvents) with overflow handling; always provide manual and periodic fallback rescans.
3. Reconcile renames/moves using file ids/fingerprints so watch history and metadata survive; deletions become tombstones for a grace period before purge.
4. Debounce notification storms (e.g., large copy operations) and avoid scanning files still being written.
5. Disable watchers and timers immediately when the library is turned off or the app is inactive per Slice 140.
6. Tests: rename, move across roots, delete, modify, replace-with-different-file, notification overflow, removable media disappearance.
NOT IN SCOPE: network shares (Slice 113).
ACCEPTANCE:
- [ ] Rename, delete, and modify scenarios reconcile correctly; watchers stop when disabled.
VERIFY: `ctest -R rescan`
COMMIT: feat(catalog): add incremental rescan and change reconciliation
````

### Slice 090 — Library browsing UI

````text
EXECUTE SLICE 090 — Library views   [Phase 6 | Needs: 085, 060, 047]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: Fast, virtualized browsing with honest empty/loading/error states.
INSTRUCTIONS:
1. Add views: Folders, Recent, Videos, Music (Albums/Artists/Tracks), Playlists, with a sidebar (desktop) / bottom bar (Android).
2. Back all lists with paged, virtualized models (fetchMore/canFetchMore) querying the repository off the UI thread; never load the whole catalog into memory.
3. Provide grid and list modes, sort options, and stable scroll position restore.
4. Implement empty (with call to action), loading (skeleton), and error states; show scan progress non-intrusively.
5. Make everything keyboard- and screen-reader-accessible (row roles, selection, context menus).
6. Benchmark with a 100k-item catalog: first paint, scroll FPS, memory; record numbers.
NOT IN SCOPE: thumbnails (Slice 091), search (Slice 093).
ACCEPTANCE:
- [ ] Large-catalog browsing stays responsive; states are correct.
VERIFY: `ctest -R library_ui`; benchmark attached
COMMIT: feat(ui): add virtualized library browsing
````

### Slice 091 — Artwork and thumbnails

````text
EXECUTE SLICE 091 — Thumbnail & artwork cache   [Phase 6 | Needs: 090, 086]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: Generated thumbnails with strict budgets and privacy controls.
INSTRUCTIONS:
1. Generate video thumbnails (single frame at a heuristic timestamp) and extract embedded artwork via a sandboxed/size-capped path; only when the library feature is enabled.
2. Store in a content-addressed cache directory with LRU eviction and a configurable max size (default documented); use sized variants to avoid decoding large images in lists.
3. Make generation cancellable, low-priority, and rate-limited; pause when on battery saver or inactive.
4. Provide "Clear thumbnails" and "Disable thumbnails" controls; thumbnails are never uploaded or shared.
5. Handle failures (corrupt media) by caching a negative result with expiry.
6. Tests: eviction, size limits, invalidation on file change, cancellation, no thumbnailing when disabled.
NOT IN SCOPE: online artwork providers.
ACCEPTANCE:
- [ ] Cache invalidation and storage limits are tested; disabled mode produces no files.
VERIFY: `ctest -R thumbnails`
COMMIT: feat(catalog): add bounded thumbnail and artwork cache
````

### Slice 092 — Resume and watch history

````text
EXECUTE SLICE 092 — Watch history   [Phase 6 | Needs: 085, 058]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: Predictable resume and completion tracking, fully clearable.
INSTRUCTIONS:
1. Migrate recents to the SQLite watch_state table, preserving existing data via a migration test.
2. Implement configurable resume threshold, per-item position, completion state (auto-mark watched at >= N%), and manual mark watched/unwatched.
3. Throttle position persistence (e.g., every 5–10 s and on pause/stop/background) and flush on shutdown and crash-recovery paths.
4. Provide granular clear: per item, per folder, all history; "history off" stops all writes immediately.
5. Show progress bars/watched badges in library views without extra queries per row (join/batched).
6. Tests: thresholds, edge positions, rapid seeks, crash-simulated flush, clearing.
NOT IN SCOPE: cross-device sync.
ACCEPTANCE:
- [ ] Resume behavior is predictable and test-covered; clearing removes everything.
VERIFY: `ctest -R watch_history`
COMMIT: feat(catalog): add watch history and resume
````

### Slice 093 — Search and filters

````text
EXECUTE SLICE 093 — Library search   [Phase 6 | Needs: 085, 090]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: Fast local search with parameterized queries.
INSTRUCTIONS:
1. Add an FTS5 index (or documented alternative) for title/artist/album/filename with Unicode-aware tokenization; keep it in sync via triggers or batched updates.
2. Implement filters: type, duration range, resolution, codec, watched state, added date, root.
3. Use parameterized SQL only; sanitize/escape FTS query syntax so user input cannot cause syntax errors or injection.
4. Debounce search input; run queries off the UI thread and cancel superseded queries.
5. Provide search-as-you-type results with highlighting and accessible announcements of result counts.
6. Tests: Unicode, diacritics, empty query, special characters (`"`, `*`, `NEAR`), 100k-row latency (target < 100 ms), injection attempts.
NOT IN SCOPE: fuzzy/semantic/AI search.
ACCEPTANCE:
- [ ] Search is responsive and uses parameterized SQL; hostile queries are handled.
VERIFY: `ctest -R library_search`
COMMIT: feat(catalog): add FTS search and filters
````

### Slice 094 — Playlist persistence in the database

````text
EXECUTE SLICE 094 — Persistent playlists & queue restore   [Phase 6 | Needs: 085, 018, 060]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: User playlists and optional queue restoration.
INSTRUCTIONS:
1. Implement `IPlaylistStore` on SQLite: create/rename/delete, add/remove/reorder entries with stable ordering keys (avoid O(n) renumbering on each move).
2. Support smart-playlist groundwork (saved filter definitions) as data only; UI deferred.
3. Optionally restore last queue and position on launch (setting, default documented); missing items are marked unavailable, not dropped silently.
4. Reuse M3U import/export from Slice 059 and keep JSON schema compatibility from Slice 018.
5. Handle concurrent edits and transactional integrity (a failed reorder leaves the playlist unchanged).
6. Tests: 10k-entry playlists, reorder stress, missing media, deletion cascades.
NOT IN SCOPE: sync, sharing.
ACCEPTANCE:
- [ ] Playlists persist across restarts; missing media is surfaced; transactions are safe.
VERIFY: `ctest -R playlist_store`
COMMIT: feat(catalog): add persistent playlists and queue restore
````

### Slice 095 — Library backup, export, and reset

````text
EXECUTE SLICE 095 — Library data portability   [Phase 6 | Needs: 092, 094]
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
GOAL: Users own their data: export, import, wipe.
INSTRUCTIONS:
1. Implement export of playlists, watch history, bookmarks, and settings to a versioned JSON/zip archive with no absolute paths unless the user opts in.
2. Implement import with strict validation, size limits, safe archive extraction (no path traversal, no zip bombs: cap entries/ratio/size), and a dry-run preview.
3. Implement "Delete all library data" and "Reset app" flows with confirmation and an irreversible-action message; verify files actually disappear.
4. Keep export format documented in docs/user/DATA_FORMAT.md with a schema version.
5. Add automatic pre-migration DB backups with retention limits.
6. Tests: round-trip, malicious archive samples, partial import failure rollback.
NOT IN SCOPE: cloud sync.
ACCEPTANCE:
- [ ] Round-trip works; hostile archives are rejected; wipe leaves no catalog data.
VERIFY: `ctest -R data_portability`
COMMIT: feat(catalog): add export, import, and wipe of user data
````

> **Phase 6 Gate:** 100k-item scan/browse/search meets targets · library fully optional and wipeable · no scanning when disabled.

---

## Phase 7 — Playback power features

> Rule for every slice in this phase: if the engine or platform cannot do it, the control is **disabled or hidden with an explanation** — never a fake control.

### Slice 096 — Chapters

````text
EXECUTE SLICE 096 — Chapters   [Phase 7 | Needs: 034, 049]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: Chapter navigation from container metadata.
INSTRUCTIONS:
1. Parse the engine's chapter list into a domain `Chapter` model (index, title, start/end), bounds-checked, with Unicode-safe titles and fallback names ("Chapter 3"). Wire live chapter-list node parsing into the mpv event path first (it was deferred from Slice 044; add it to the observed-property table and the mapper tests, as was done for track-list).
2. Implement next/previous chapter and jump-to-chapter through the service; handle files with no chapters (controls disabled).
3. Render chapter ticks on the scrubber with hover title tooltips and a chapter list panel.
4. Handle malformed chapter data: overlapping, out-of-order, beyond-duration, zero-length — normalize or ignore with a debug log.
5. Keep shortcut bindings registered in the Action registry (PgUp/PgDn defaults) and update SHORTCUTS.md automatically.
6. Test with the generated chaptered fixture and malformed-chapter variants.
NOT IN SCOPE: chapter editing, bookmarks (Slice 097).
ACCEPTANCE:
- [ ] Chapter metadata parsed safely; navigation works; absent chapters disable controls.
VERIFY: `ctest -R chapters`
COMMIT: feat(playback): add chapter navigation
````

### Slice 097 — Bookmarks

````text
EXECUTE SLICE 097 — Bookmarks   [Phase 7 | Needs: 085, 096]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: User bookmarks with labels, persisted privately.
INSTRUCTIONS:
1. Add bookmark domain model (item id, position, label, created time) and `IBookmarkRepository` on SQLite.
2. Implement add-at-current-position (shortcut), rename, delete, jump; show bookmarks on the scrubber and in a list panel. Support an optional short text note per bookmark (length-capped, Unicode-safe, shown in the list and tooltip, included in export/import).
3. Survive media relocation: key by item identity/fingerprint with fallback to locator.
4. Respect the history-off setting (bookmarks are explicit user data, so allow them, but make this behavior visible in Privacy settings).
5. Include bookmarks in export/import (Slice 095).
6. Tests: persistence, duplicate positions, label Unicode/length limits, deletion with media removal.
NOT IN SCOPE: sharing bookmarks.
ACCEPTANCE:
- [ ] Bookmark persistence and jump are tested; export/import includes them.
VERIFY: `ctest -R bookmarks`
COMMIT: feat(catalog): add bookmarks
````

### Slice 098 — Frame stepping and AB repeat

````text
EXECUTE SLICE 098 — Frame step & A-B loop   [Phase 7 | Needs: 036, 049]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: Precise navigation tools with defensive handling of bad inputs.
INSTRUCTIONS:
1. Implement frame-step forward/back through the engine commands where supported; set capability flag false otherwise and disable the controls.
2. Implement A-B repeat: set A, set B, clear; enforce A < B (reject or swap per documented rule), minimum loop length, and clamp to duration.
3. Show loop markers on the scrubber; looping must survive seeks inside the range and clear on new media.
4. Frame-step must pause playback automatically and show current frame/time; handle media with variable frame rate or missing frame timing gracefully.
5. Add keyboard shortcuts (`,` `.` for frame step; `L` for loop cycle) via the Action registry.
6. Tests: invalid marker order, B before A, loop at EOF, step at start/end, VFR fixture.
NOT IN SCOPE: video editing/export.
ACCEPTANCE:
- [ ] Controls handle missing frame timing and invalid marker order gracefully.
VERIFY: `ctest -R abloop`
COMMIT: feat(playback): add frame stepping and A-B repeat
````

### Slice 099 — Equalizer

````text
EXECUTE SLICE 099 — Equalizer   [Phase 7 | Needs: 037]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: A safe EQ through a supported filter path.
INSTRUCTIONS:
1. Confirm the supported mpv/FFmpeg audio-filter path (e.g., `equalizer`/`superequalizer`/`firequalizer` via `af`) in the pinned build; record the choice and its latency/CPU characteristics.
2. Define 10-band model (frequency, gain range e.g. ±12 dB) with presets (Flat, Bass boost, Vocal, ...), user presets, and reset. Add channel balance (left/right) and a night-mode dynamic range compression option (verify the supported filter in the pinned mpv/ffmpeg; label its tradeoffs). Volume boost above 100% (Slice 037 soft-boost) must require the limiter to be enabled and show the clipping warning.
3. Add a preamp/limiter safeguard to prevent clipping when bands are boosted; show a clipping warning if the safeguard engages.
4. Apply/clear filter chains atomically without audible glitches or audio dropouts; validate the filter string is built from typed values only (no string injection).
5. Persist EQ state and expose capability false when the build lacks the filter.
6. Tests: filter-string generation, bounds, persistence, and an audio test measuring output gain on a sine fixture within tolerance.
NOT IN SCOPE: spatial audio, per-device EQ profiles.
ACCEPTANCE:
- [ ] Audio tests and UI state persistence pass; clipping safeguard verified.
VERIFY: `ctest -R equalizer`
COMMIT: feat(playback): add equalizer with clipping safeguard
````

### Slice 100 — Video adjustment controls

````text
EXECUTE SLICE 100 — Brightness/contrast/saturation/hue/gamma   [Phase 7 | Needs: 043]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: Truthful image adjustments only where supported.
INSTRUCTIONS:
1. Probe which adjustments the active video output/render path actually supports and set per-control capability flags.
2. Implement bounded sliders with numeric entry, reset per control and reset all, applied live.
3. Show a short explanation that results vary by display/codec/render path; disable (don't fake) unsupported controls.
4. Persist per-session by default; optional per-item persistence only when history is enabled.
5. Ensure adjustments reapply after file change, render-context recreation, and hardware-decode fallback.
6. Test capability matrix handling and the reapply behavior; verify no per-frame CPU regression with adjustments active.
NOT IN SCOPE: LUTs, shaders, tone mapping (Slice 102).
ACCEPTANCE:
- [ ] Unsupported controls are disabled or clearly unavailable; no false behavior.
VERIFY: `ctest -R video_adjust`
COMMIT: feat(playback): add capability-aware video adjustments
````

### Slice 101 — Audio visualization

````text
EXECUTE SLICE 101 — Audio visualization   [Phase 7 | Needs: 048, 099]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: Optional, cheap visualization that never harms playback.
INSTRUCTIONS:
1. Choose a data source (engine-provided filter such as `showcqt`/`avectorscope`, or an app-side analyzer on a tapped PCM copy) and justify it against CPU and latency cost.
2. Implement 1–2 lightweight visualizations (spectrum bars, waveform) with a low-cost mode (reduced FPS/bands) selectable in settings; default is OFF.
3. Run the analyzer off the audio and UI threads with bounded buffers; drop frames rather than block audio.
4. Stop all visualization work immediately when hidden, minimized, paused, or the setting is disabled.
5. Respect reduced-motion and avoid flashing patterns (document photosensitivity safeguards: no rapid full-screen flashes > 3 Hz).
6. Benchmark CPU/frame-drops with visualization on vs off using the harness; record the delta.
NOT IN SCOPE: complex shader visualizers, plugin visualizers.
ACCEPTANCE:
- [ ] Visualization can be disabled and doesn't materially degrade the playback benchmark.
VERIFY: `tools/benchmarks/run.sh --scenario viz` + `ctest -R visualization`
COMMIT: feat(playback): add optional low-cost audio visualization
````

### Slice 102 — HDR and color handling

````text
EXECUTE SLICE 102 — HDR & color pipeline   [Phase 7 | Needs: 043, 069]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: Document what works; ship only validated behavior with SDR fallback.
INSTRUCTIONS:
1. Write docs/architecture/HDR_COLOR.md: per-platform/engine capabilities for HDR10/HLG/Dolby Vision (as base layer), tone mapping, color-space/primaries/range detection, and display HDR modes.
2. Implement detection of source color metadata and a safe default: tone-map HDR to SDR on non-HDR displays using the engine's validated tone-mapping options.
3. Expose a minimal "HDR/Tone mapping" setting with clear labels (Auto / Force SDR tone-map); no HDR passthrough claims unless validated on test hardware.
4. Validate with HDR10/HLG test fixtures on at least two displays (HDR-capable and SDR) per platform where hardware exists; record results.
5. Detect and document color-range (limited/full) and chroma issues; fix washed-out/crushed black defaults.
6. Keep a test matrix table: display, OS, GPU, file, output path, result, notes.
NOT IN SCOPE: custom shader pipelines, calibration tools.
ACCEPTANCE:
- [ ] Test matrix records displays, files, and output path; no unsupported HDR claims.
VERIFY: matrix in docs/qa/HDR_MATRIX.md
COMMIT: feat(playback): add validated HDR detection and SDR tone-mapping
````

### Slice 103 — Hardware decode diagnostics

````text
EXECUTE SLICE 103 — HW decode capability reporting   [Phase 7 | Needs: 034]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: Know what hardware decode is actually in use, never guess from GPU names.
INSTRUCTIONS:
1. Query the engine for the active decoder (`hwdec-current`, `video-codec`) and expose `DecodePathInfo` (hardware/software, API such as d3d11va/videotoolbox/vaapi/mediacodec, codec, resolution).
2. Build a diagnostics panel/command that lists compiled-in hwdec APIs, the selected one, and the reason for fallback if software is in use.
3. Provide hwdec policy setting: Auto-safe (default), Prefer hardware, Software only; map to engine options with validation.
4. Never infer capability from GPU model strings; rely on actual engine probe results and log them (redacted).
5. Include decode info in the stats overlay (Slice 107) and the diagnostic export (Slice 130).
6. Tests with mocked probe results and real-fixture checks per platform where hardware exists.
NOT IN SCOPE: fallback logic (Slice 104).
ACCEPTANCE:
- [ ] Reported decode path matches ground truth on test machines; no GPU-name assumptions.
VERIFY: `ctest -R hwdec_info` + per-platform notes
COMMIT: feat(playback): add hardware-decode diagnostics
````

### Slice 104 — Hardware decode fallback

````text
EXECUTE SLICE 104 — Safe HW decode fallback   [Phase 7 | Needs: 103]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: Failed hardware decode degrades to software without user-visible breakage.
INSTRUCTIONS:
1. Detect hwdec failures (init error, mid-stream decode errors, green/black frame heuristics via engine messages) and trigger a controlled fallback preserving position.
2. Implement retry policy: at most one automatic fallback per item per session, remember the failure for that codec/driver combo for the session, avoid flip-flopping.
3. Surface a subtle notice ("Using software decoding") with a link to diagnostics; never an error modal.
4. Provide `--hwdec=no` CLI flag and a settings toggle for known-bad drivers; document known issue patterns.
5. Add fault injection (mock engine and real forced-failure option) to test the fallback path deterministically.
6. Tests: forced software decode, init failure fallback, mid-stream failure fallback, position preserved within tolerance.
NOT IN SCOPE: driver workarounds database.
ACCEPTANCE:
- [ ] Forced software decode and fallback cases are tested; position preserved.
VERIFY: `ctest -R hwdec_fallback`
COMMIT: feat(playback): add hardware-decode fallback policy
````

### Slice 105 — Loudness and ReplayGain

````text
EXECUTE SLICE 105 — ReplayGain / loudness normalization   [Phase 7 | Needs: 099, 086]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: Consistent volume across tracks without clipping.
INSTRUCTIONS:
1. Read ReplayGain tags (track/album) via metadata extraction and apply through the engine's replaygain options; modes: Off, Track, Album.
2. Add an optional dynamic-range/loudness normalization mode (e.g., `loudnorm`/`dynaudnorm` filter) clearly labeled with its tradeoffs and CPU cost.
3. Implement pre-amp and a clipping-prevention option that interacts correctly with the equalizer's limiter.
4. Provide capability gating and a diagnostics line showing the applied gain.
5. Persist settings; default Off (non-surprising) with onboarding mention.
6. Tests with fixtures at known loudness: verify gain math, clipping prevention, missing tags fallback.
NOT IN SCOPE: loudness scanning of the whole library.
ACCEPTANCE:
- [ ] Gain applied per mode with no clipping; missing tags handled.
VERIFY: `ctest -R replaygain`
COMMIT: feat(playback): add ReplayGain and loudness normalization
````

### Slice 106 — Subtitle styling controls

````text
EXECUTE SLICE 106 — Subtitle style & placement   [Phase 7 | Needs: 039, 046]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: Accessibility-first subtitle appearance.
INSTRUCTIONS:
1. Add settings for size, font family, color, outline, shadow, background box/opacity, bottom margin, and position; defaults chosen for legibility (high-contrast outline, readable size).
2. Provide presets (Default, High contrast, Large text, Dyslexia-friendly font if licensed and bundled) with licenses recorded in ASSETS.md.
3. Decide behavior for styled ASS/SSA: option to override ASS styles vs respect them; document tradeoffs and default.
4. Support font fallback for CJK/RTL/emoji; ship or reference fonts with licenses and verify rendering of non-Latin scripts.
5. Add a live preview in settings and ensure the overlay never collides with controls (dynamic margin).
6. Tests across SRT, ASS, VTT fixtures; reset-to-default verified.
NOT IN SCOPE: subtitle editing, OCR of bitmap subtitles.
ACCEPTANCE:
- [ ] Styles apply across tested subtitle types and reset correctly; defaults are accessible.
VERIFY: `ctest -R sub_style` + screenshots in docs/qa/SUBTITLES.md
COMMIT: feat(playback): add subtitle styling controls
````

### Slice 107 — Playback statistics overlay

````text
EXECUTE SLICE 107 — Stats overlay   [Phase 7 | Needs: 103]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
GOAL: Transparent, honest playback metrics for users and testers.
INSTRUCTIONS:
1. Build a toggleable overlay (shortcut `I`) showing codec, resolution, fps, bitrate, decoder path, dropped frames (decoder/VO), A/V sync offset, cache state, audio device/format.
2. Source values from engine properties via a throttled (e.g., 2–4 Hz) observer; zero cost when hidden.
3. Make the overlay screen-reader accessible (read on demand, not continuously) and copyable as plain text for bug reports (redacted of paths).
4. Add a "copy diagnostics" action that outputs a compact, redacted report.
5. Never hide dropped frames; show counters since playback start and since last reset.
6. Tests: formatting, redaction, zero-overhead-when-hidden verification (no property observers active).
NOT IN SCOPE: telemetry upload.
ACCEPTANCE:
- [ ] Overlay is accurate, redacted, and costs nothing when hidden.
VERIFY: `ctest -R stats_overlay`
COMMIT: feat(ui): add playback statistics overlay
````

### Slice 108 — Network stream baseline

````text
EXECUTE SLICE 108 — URL playback baseline   [Phase 7 | Needs: 035, 056]
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
SETUP NOTE (NETWORK): All tests run against a local controlled server; no internet or third-party services in tests. Threat model, consent, and off-by-default come before enabling any network feature. No credentials in logs. Verify which protocols the Windows mpv and the Linux CI mpv were built with — they differ. Standing rules (Part 3A) apply.
GOAL: Safe opt-in playback of http(s) streams.
INSTRUCTIONS:
1. Implement `NetworkUrl` parsing and validation (scheme allow-list: http, https; reject `file:`, `javascript:`, custom schemes, embedded credentials in the URL, and control characters).
2. Require explicit user confirmation before the first network access in a session (and a remembered "always allow https" setting, default off); show the host being contacted.
3. Configure engine network options: connect/read timeouts, max redirects, TLS verification ON, no auto yt-dlp/ytdl hooks, user-agent without PII.
4. Redact URLs (host only) in logs and UI details; never log query strings, tokens, or credentials.
5. Handle failure modes: DNS failure, TLS failure, 4xx/5xx, stalled stream, mid-stream disconnect with a retry/cancel UI and buffering indicator.
6. Tests with a local controlled test server (generated HTTP fixture server with range support, slow responses, redirects, bad TLS) and malformed/hostile URLs.
NOT IN SCOPE: HLS/DASH/RTSP (Slice 112), authentication (Slice 109/113).
ACCEPTANCE:
- [ ] Valid stream fixtures play; malformed/untrusted URLs fail safely; no credential logging.
VERIFY: `ctest -R network_stream`
COMMIT: feat(playback): add safe network stream playback
````

> **Phase 7 Gate:** every feature degrades honestly · benchmarks show no regression with features off · capability matrix per platform documented.

---

## Phase 8 — Network, subtitles, and advanced I/O

### Slice 109 — Credential store abstraction

````text
EXECUTE SLICE 109 — Secure credential storage   [Phase 8 | Needs: 025, 108]
SETUP NOTE (PLATFORM): Per-OS adapters behind interfaces. Windows behavior is tested here; Linux is built in CI with fakes; macOS is untested or BLOCKED. Never mark an item MET from a different OS. Credential Manager (109) is testable on Windows; Secret Service/Keychain are untested. Standing rules (Part 3A) apply.
GOAL: One audited place for secrets; plaintext storage is forbidden.
INSTRUCTIONS:
1. Define `ICredentialStore` (put/get/delete by opaque key) with platform backends: Windows Credential Manager/DPAPI, macOS Keychain, Linux Secret Service (libsecret) via portal, Android Keystore-backed storage.
2. Define a clear "unavailable backend" behavior: refuse to persist secrets (session-only memory) rather than falling back to plaintext; inform the user.
3. Ensure secrets never appear in logs, crash output, settings JSON, exports, or diagnostics (Sensitive<T> everywhere).
4. Zero memory buffers after use where practical; avoid copying secrets into long-lived QStrings.
5. Write a short threat model (docs/security/CREDENTIALS.md) covering local malware, other users, backups, and swap.
6. Tests with fake backend: round-trip, deletion, unavailable-backend path, redaction.
NOT IN SCOPE: using credentials for SMB/WebDAV (Slice 113).
ACCEPTANCE:
- [ ] No plaintext storage path exists; unavailable backend degrades safely.
VERIFY: `ctest -R credentials`; `grep -rn "password" src` reviewed
COMMIT: feat(security): add credential store abstraction
````

### Slice 110 — Subtitle discovery design

````text
EXECUTE SLICE 110 — Subtitle provider abstraction & review checklist   [Phase 8 | Needs: 039, 108]
SETUP NOTE (NETWORK): All tests run against a local controlled server; no internet or third-party services in tests. Threat model, consent, and off-by-default come before enabling any network feature. No credentials in logs. Verify which protocols the Windows mpv and the Linux CI mpv were built with — they differ. Standing rules (Part 3A) apply.
GOAL: A reviewed design before any provider code exists.
INSTRUCTIONS:
1. Define `ISubtitleProvider` (search by hash/title/language, download, attribution, rate-limit hints) and result model, with no provider-specific types leaking.
2. Write the legal/privacy review checklist: provider ToS and API terms, permitted use, attribution, rate limits, what identifying data (file hash, filename, IP) is sent, jurisdiction considerations.
3. Define the consent model: explicit per-session or per-search user action, preview of exactly what will be transmitted, easy global disable, no background lookups.
4. Specify credential handling through Slice 109 and API-key policy (user-supplied keys; no keys embedded in the repo).
5. Document downloaded-subtitle trust handling: size caps, charset detection, sanitized rendering path, no execution of embedded content.
6. Record the design in an ADR with a go/no-go gate for Slice 111.
NOT IN SCOPE: scraping, any network code, credentials.
ACCEPTANCE:
- [ ] Interface and consent model documented; checklist complete.
VERIFY: ADR review.
COMMIT: docs(subtitles): add provider abstraction and consent design
````

### Slice 111 — Subtitle search and download

````text
EXECUTE SLICE 111 — One subtitle provider   [Phase 8 | Needs: 110, 109]
SETUP NOTE (NETWORK): All tests run against a local controlled server; no internet or third-party services in tests. Threat model, consent, and off-by-default come before enabling any network feature. No credentials in logs. Verify which protocols the Windows mpv and the Linux CI mpv were built with — they differ. Standing rules (Part 3A) apply.
GOAL: A single, legally cleared provider integration with explicit consent.
INSTRUCTIONS:
1. Implement exactly one provider that passed the Slice 110 checklist; the user supplies their own API credentials via the credential store.
2. Build a search UI: language selection, results with source attribution, preview of what will be sent, and a clear "Search online" action (never automatic).
3. Enforce rate limits, timeouts, and retry/backoff; handle quota exhaustion and API errors with clear messages.
4. Validate downloaded files (size cap, extension, charset) before passing to the Slice 039 loader; store only with user consent and in an app cache with limits.
5. Show source attribution and licensing notes; provide a visible "Disable online subtitles" master switch.
6. Tests use mocked provider responses (recorded fixtures); verify no secrets are embedded and none logged.
NOT IN SCOPE: multiple providers, auto-download.
ACCEPTANCE:
- [ ] Tests use mocks; secrets are not embedded; consent shown before any network request.
VERIFY: `ctest -R subtitle_provider`; secret scan
COMMIT: feat(subtitles): add consent-based subtitle search
````

### Slice 112 — Streaming protocol expansion

````text
EXECUTE SLICE 112 — HLS/DASH/RTSP via the engine   [Phase 8 | Needs: 108]
SETUP NOTE (NETWORK): All tests run against a local controlled server; no internet or third-party services in tests. Threat model, consent, and off-by-default come before enabling any network feature. No credentials in logs. Verify which protocols the Windows mpv and the Linux CI mpv were built with — they differ. Standing rules (Part 3A) apply.
GOAL: Add protocols only through backend capability, with honest docs.
INSTRUCTIONS:
1. Inventory protocols supported by the pinned mpv/FFmpeg build (HLS, DASH, RTSP, RTMP, SRT, ...) and record in docs/architecture/PROTOCOLS.md with per-platform status.
2. Enable an allow-list (initially HLS/DASH; evaluate RTSP) — disable others in engine options (`protocol_whitelist`) to reduce attack surface. Enable RTSP natively only if the pinned engine build supports it and it passes a local test stream; keep it off by default behind a setting with a confirmation (plugins are not a protocol mechanism).
3. Add ABR/quality selection exposure only if the engine surfaces it; otherwise show current variant info.
4. Build controlled test streams (generated HLS with segments, DASH manifest) served from the local test server; test seek, live/unknown duration, discontinuity, 404 segments.
5. Handle live streams in UI (no seekbar duration, "Live" badge, behind-live indicator) via existing capability model.
6. Document limitations (DRM unsupported, latency, codec constraints) and maintain a compatibility table.
NOT IN SCOPE: DRM, extractor integrations, adding duplicate protocol stacks.
ACCEPTANCE:
- [ ] Each implemented protocol has fixtures and documented limitations; allow-list enforced.
VERIFY: `ctest -R protocols`
COMMIT: feat(playback): enable allow-listed streaming protocols
````

### Slice 113 — SMB/WebDAV network locations

````text
EXECUTE SLICE 113 — Network locations (design first)   [Phase 8 | Needs: 109, 088]
SETUP NOTE (NETWORK): All tests run against a local controlled server; no internet or third-party services in tests. Threat model, consent, and off-by-default come before enabling any network feature. No credentials in logs. Verify which protocols the Windows mpv and the Linux CI mpv were built with — they differ. Standing rules (Part 3A) apply.
GOAL: Threat model and credential handling documented BEFORE enabling any feature.
INSTRUCTIONS:
1. Write the threat model (docs/security/NETWORK_LOCATIONS.md): credential theft, MITM, SSRF-like abuse of LAN, malicious servers, path traversal, huge listings.
2. Choose implementation per platform via ADR: OS-mounted shares (preferred), vetted library (e.g., libsmb2/libcurl WebDAV), or engine-native protocols; reject hand-rolled protocol code.
3. Implement browsing + playback for the chosen minimum (WebDAV over HTTPS first), with TLS verification mandatory and certificate-pinning/trust-on-first-use UX defined for self-signed.
4. Store credentials only via Slice 109; support anonymous/guest where possible; never embed credentials in URLs.
5. Gate behind an explicit "Network locations" opt-in and the network-confirmation policy; scanning network locations into the library is a separate opt-in with caps.
6. Tests with a local WebDAV/SMB test server container: auth success/failure, TLS failure, huge directory, symlink traversal attempts.
NOT IN SCOPE: NFS, FTP, cloud-provider APIs.
ACCEPTANCE:
- [ ] Threat model, credential approach, and tests documented before the feature is enabled by default (it stays OFF).
VERIFY: `ctest -R net_locations`
COMMIT: feat(network): add opt-in network locations
````

### Slice 114 — DLNA/UPnP discovery

````text
EXECUTE SLICE 114 — LAN discovery (opt-in)   [Phase 8 | Needs: 113]
SETUP NOTE (NETWORK): All tests run against a local controlled server; no internet or third-party services in tests. Threat model, consent, and off-by-default come before enabling any network feature. No credentials in logs. Verify which protocols the Windows mpv and the Linux CI mpv were built with — they differ. Standing rules (Part 3A) apply.
GOAL: Discovery only with explicit permission; no silent broadcast.
INSTRUCTIONS:
1. Implement SSDP discovery and UPnP/DLNA content-directory browsing via a vetted library or minimal, fuzz-tested parser; no discovery at startup.
2. Require a user action ("Search local network") and display the network interface/subnet that will be used; restrict to private address ranges and ignore responses from outside the local subnet.
3. Parse XML defensively (disable external entities/DTD, size and depth caps, timeouts); treat all device-supplied URLs as untrusted and re-validate them.
4. Provide a master disable switch and ensure no multicast sockets stay open when disabled.
5. Handle platform permissions (macOS local network prompt, Android multicast lock/permissions) explicitly with clear explanations.
6. Tests with mocked devices, malicious XML (billion-laughs, huge docs), and hostile URLs.
NOT IN SCOPE: DLNA renderer/server mode, casting (Slice 115).
ACCEPTANCE:
- [ ] Discovery can be disabled, closes sockets when off, and hostile responses are rejected.
VERIFY: `ctest -R upnp`
COMMIT: feat(network): add opt-in UPnP discovery
````

### Slice 115 — Casting feasibility spike

````text
EXECUTE SLICE 115 — Casting spike (decision record)   [Phase 8 | Needs: 114]
SETUP NOTE (NETWORK): All tests run against a local controlled server; no internet or third-party services in tests. Threat model, consent, and off-by-default come before enabling any network feature. No credentials in logs. Verify which protocols the Windows mpv and the Linux CI mpv were built with — they differ. Standing rules (Part 3A) apply.
GOAL: Evidence-based proceed/defer decision; no universal-casting promises.
INSTRUCTIONS:
1. Compare targets: Chromecast/Google Cast, AirPlay, DLNA renderer push, Miracast; for each note SDK/licensing, platform availability, codec/transcoding needs, DRM issues, and legal terms.
2. Build throwaway prototypes (in a spike/ directory, not shipped) for the two most promising targets to measure latency, seek behavior, and failure modes.
3. Record UX limitations (sender vs receiver playback, subtitles, audio tracks, queue handoff).
4. Estimate effort and ongoing maintenance cost; identify privacy implications (device discovery, cloud dependence).
5. Write the ADR with a clear proceed/defer recommendation and revisit triggers.
6. Delete or clearly quarantine prototype code and ensure no new dependencies leak into the main build.
NOT IN SCOPE: shipping any casting feature.
ACCEPTANCE:
- [ ] ADR recommends proceed/defer with evidence and effort estimate; no prototype code in release targets.
VERIFY: ADR review; `git grep spike` limited to spike/.
COMMIT: docs(casting): add casting feasibility ADR
````

### Slice 116 — Remote-control input

````text
EXECUTE SLICE 116 — Remote & HID input mapping   [Phase 8 | Needs: 052]
SETUP NOTE (NETWORK): All tests run against a local controlled server; no internet or third-party services in tests. Threat model, consent, and off-by-default come before enabling any network feature. No credentials in logs. Verify which protocols the Windows mpv and the Linux CI mpv were built with — they differ. Standing rules (Part 3A) apply.
GOAL: Consistent mapping for remotes, gamepads, and media keys.
INSTRUCTIONS:
1. Extend the Action registry with input-device bindings (media keys, HID consumer controls, gamepad buttons, IR remotes via OS key events).
2. Define a mapping layer with profiles, conflict detection against keyboard shortcuts, and per-device remaps persisted in settings.
3. Provide an input-test screen showing detected events (helps users debug remotes) — local only, no logging of identifiers beyond the session.
4. Handle repeat/long-press semantics and debouncing consistently.
5. Document default mappings in docs/user/INPUT.md (generated from the registry).
6. Tests with synthetic events: conflicts, repeats, profile switching.
NOT IN SCOPE: network remote-control API/app (document as future; requires its own threat model).
ACCEPTANCE:
- [ ] Mapping documented and conflicts configurable.
VERIFY: `ctest -R input_mapping`
COMMIT: feat(input): add remote and gamepad input mapping
````

### Slice 117 — Large-screen / TV-friendly mode

````text
EXECUTE SLICE 117 — 10-foot UI   [Phase 8 | Needs: 116, 046]
SETUP NOTE (NETWORK): All tests run against a local controlled server; no internet or third-party services in tests. Threat model, consent, and off-by-default come before enabling any network feature. No credentials in logs. Verify which protocols the Windows mpv and the Linux CI mpv were built with — they differ. Standing rules (Part 3A) apply.
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: A directional-navigation UI for TVs and couch use.
INSTRUCTIONS:
1. Add a large-screen layout profile (bigger targets/typography via tokens) selectable by setting and auto-suggested on Android TV/leanback and large displays.
2. Implement complete D-pad/arrow-key focus navigation with predictable focus rings and no focus traps; define focus memory per screen.
3. Simplify the library and player screens for remote use (large rows, minimal text input, on-screen keyboard support).
4. Support Android TV manifest requirements (leanback launcher, banner) if the Android target includes TV; otherwise document as out of scope.
5. Verify overscan-safe margins and readability at distance; add contrast checks.
6. Tests: focus traversal across all screens, no-mouse operation, screenshot checks at 1080p/4K.
NOT IN SCOPE: voice control, casting UI.
ACCEPTANCE:
- [ ] All screens operable by D-pad alone; focus order verified.
VERIFY: `ctest -R tv_focus` + device checklist
COMMIT: feat(ui): add large-screen navigation mode
````

> **Phase 8 Gate:** every network-facing feature has a threat model and a master off-switch · credentials never stored in plaintext · all discovery/network features default OFF.

---

## Phase 9 — Plugin system and extensibility (defer until core is stable)

> **Entry condition:** do not start until Phases 1–7 are complete, the benchmark harness exists (Slice 136 may be pulled forward), and the threat model (Slice 129) is drafted. Plugins stay **disabled by default** throughout.

### Slice 118 — Plugin threat model and API proposal

````text
EXECUTE SLICE 118 — Plugin threat model & API proposal   [Phase 9 | Needs: 045, 109]
SETUP NOTE (PLUGIN): Do not start until Phases 1-7 are done and the threat model (Slice 129) is drafted. Choose the runtime by ADR with pinned versions and licenses. Plugins are off by default. Hostile sample plugins are mandatory tests. Standing rules (Part 3A) apply.
GOAL: A reviewed design; zero plugin code loaded yet.
INSTRUCTIONS:
1. Write docs/security/PLUGINS.md: assets, attacker models (malicious plugin author, compromised update, supply chain, confused-deputy via plugin UI), and abuse cases (data exfiltration, resource exhaustion, UI spoofing, privilege escalation).
2. Define capabilities as a deny-by-default permission model (e.g., read-playback-state, add-subtitle, read-metadata, network-host-X, ui-panel) with per-plugin user grants and revocation.
3. Propose the plugin API surface: versioned, message-based, no raw engine handles, no filesystem access beyond a private data dir, explicit resource limits (CPU time, memory, message rate).
4. Compare isolation options (WASM sandbox, separate OS process with IPC, embedded scripting language) and record the recommendation in an ADR; explicitly reject loading arbitrary native shared libraries in-process.
5. Define versioning/compatibility rules (API semver, manifest `apiVersion`, deprecation policy).
6. Define the go/no-go gate: plugin loading stays off until the host prototype passes security review.
NOT IN SCOPE: any loader, host, or UI.
ACCEPTANCE:
- [ ] Threat model and API proposal reviewed; no native plugin code path exists.
VERIFY: `git grep -n dlopen src` finds nothing for plugins.
COMMIT: docs(plugins): add threat model and API proposal
````

### Slice 119 — Plugin manifest and validation

````text
EXECUTE SLICE 119 — Manifest, signatures, compatibility   [Phase 9 | Needs: 118]
SETUP NOTE (PLUGIN): Do not start until Phases 1-7 are done and the threat model (Slice 129) is drafted. Choose the runtime by ADR with pinned versions and licenses. Plugins are off by default. Hostile sample plugins are mandatory tests. Standing rules (Part 3A) apply.
GOAL: Strict, safe parsing and rejection of plugin packages.
INSTRUCTIONS:
1. Define a JSON manifest schema (id, name, version, author, apiVersion, requested capabilities, entry point, hashes, minimum app version) with strict limits on sizes and string lengths.
2. Implement a validator that rejects unknown required fields, duplicate ids, invalid semver, oversized packages, and capability requests not in the known list.
3. Choose a signature scheme (e.g., Ed25519 detached signatures over a canonical manifest + content hash) and trust model (user-imported keys / curated publisher keys); implement verification with a vetted crypto library (no custom crypto).
4. Implement safe package extraction: no path traversal, no symlinks, cap file counts/total size/compression ratio.
5. Provide clear, user-safe rejection messages and keep rejected packages out of the plugin directory.
6. Tests: malformed manifest corpus, tampered content, wrong signature, downgrade attempt, zip-slip samples; add to the fuzz seed corpus.
NOT IN SCOPE: executing plugin code.
ACCEPTANCE:
- [ ] Malformed manifests and invalid signatures are rejected; extraction is safe.
VERIFY: `ctest -R plugin_manifest`
COMMIT: feat(plugins): add manifest validation and signature checks
````

### Slice 120 — Plugin host prototype

````text
EXECUTE SLICE 120 — Constrained host prototype   [Phase 9 | Needs: 119]
SETUP NOTE (PLUGIN): Do not start until Phases 1-7 are done and the threat model (Slice 129) is drafted. Choose the runtime by ADR with pinned versions and licenses. Plugins are off by default. Hostile sample plugins are mandatory tests. Standing rules (Part 3A) apply.
GOAL: Run one sample plugin under enforced limits.
INSTRUCTIONS:
1. Implement the chosen isolation (preferred: WASM runtime with fuel/memory limits, or an isolated child process with OS sandboxing — seccomp/AppContainer/sandbox-exec where available) as an out-of-tree-style module with a narrow interface.
2. Enforce limits: memory cap, instruction/time budget per call, message rate limit, output size cap; kill and mark the plugin faulted on violation.
3. Expose a tiny host API (log, get-playback-state, register-menu-item) as imports; no ambient authority, no filesystem/network unless a granted capability brokers it.
4. Ensure host crashes or hangs never crash the app: supervise, time out, and restart-with-backoff with a cap.
5. Write a sample plugin (e.g., "show current time in title") and a hostile sample (infinite loop, memory bomb, spam) used as tests.
6. Document resource limits and allowed capabilities in docs/architecture/PLUGIN_HOST.md.
NOT IN SCOPE: UI (Slice 122), distribution, native plugins.
ACCEPTANCE:
- [ ] Prototype runs the sample plugin with bounded permissions; hostile plugin is contained.
VERIFY: `ctest -R plugin_host`
COMMIT: feat(plugins): add constrained plugin host prototype
````

### Slice 121 — Capability broker and IPC

````text
EXECUTE SLICE 121 — Capability broker   [Phase 9 | Needs: 120]
SETUP NOTE (PLUGIN): Do not start until Phases 1-7 are done and the threat model (Slice 129) is drafted. Choose the runtime by ADR with pinned versions and licenses. Plugins are off by default. Hostile sample plugins are mandatory tests. Standing rules (Part 3A) apply.
GOAL: Every plugin privilege goes through one audited choke point.
INSTRUCTIONS:
1. Implement a broker that checks granted capabilities on every host call, with per-call argument validation and rate limiting.
2. Define the IPC/message format (versioned, length-prefixed, schema-validated) and reject malformed or oversized frames.
3. Implement capability grant storage, revocation (takes effect immediately, including in-flight calls), and a durable audit log (local, redacted, user-viewable).
4. Brokered network access (if ever allowed) must be host-allow-listed per plugin, go through the network-confirmation policy, and never expose raw sockets.
5. Add a "deny-all" test mode asserting every host function fails closed without a grant.
6. Tests: privilege escalation attempts, revoked-capability calls, replayed messages, confused-deputy cases.
NOT IN SCOPE: UI for grants (Slice 122).
ACCEPTANCE:
- [ ] All host calls fail closed without grants; revocation is immediate; audit log works.
VERIFY: `ctest -R plugin_broker`
COMMIT: feat(plugins): add capability broker and audited IPC
````

### Slice 122 — Plugin management UI

````text
EXECUTE SLICE 122 — Plugin management screen   [Phase 9 | Needs: 121, 057]
SETUP NOTE (PLUGIN): Do not start until Phases 1-7 are done and the threat model (Slice 129) is drafted. Choose the runtime by ADR with pinned versions and licenses. Plugins are off by default. Hostile sample plugins are mandatory tests. Standing rules (Part 3A) apply.
GOAL: Users can inspect, enable, and revoke — with plain-language permission text.
INSTRUCTIONS:
1. Build a Plugins settings page listing name, version, publisher, source, signature status, requested vs granted capabilities.
2. Show permission requests in plain language at install time with explicit per-capability consent; default everything off.
3. Add enable/disable, revoke-capability, remove (with data deletion), and "view audit log" actions.
4. Mark faulted/over-limit plugins visibly and prevent silent re-enable loops.
5. Make plugin-contributed UI visibly attributed (badge) to prevent UI spoofing; plugins cannot draw over the player's core controls or dialogs.
6. Tests: consent flow, revocation reflected immediately, accessibility of the page.
NOT IN SCOPE: plugin store/marketplace.
ACCEPTANCE:
- [ ] User can inspect and revoke plugin capability access; global master switch disables all plugins.
VERIFY: `ctest -R plugin_ui`
COMMIT: feat(ui): add plugin management and consent UI
````

### Slice 123 — Plugin SDK docs and sample

````text
EXECUTE SLICE 123 — Plugin developer documentation   [Phase 9 | Needs: 122]
SETUP NOTE (PLUGIN): Do not start until Phases 1-7 are done and the threat model (Slice 129) is drafted. Choose the runtime by ADR with pinned versions and licenses. Plugins are off by default. Hostile sample plugins are mandatory tests. Standing rules (Part 3A) apply.
GOAL: Enough documentation for a third party to build a safe plugin.
INSTRUCTIONS:
1. Write docs/contributor/PLUGIN_SDK.md: lifecycle, capability list, limits, manifest reference, signing steps, debugging, and compatibility policy.
2. Provide a minimal SDK package (headers/bindings for the chosen runtime) and a template repository layout under examples/plugins/.
3. Add a CI job that builds and runs the sample plugin against the host with conformance tests.
4. Document security guidance for plugin authors (least privilege, no secrets, data handling) and the review/reporting process for malicious plugins.
5. Publish the API stability policy and a changelog format for plugin API versions.
NOT IN SCOPE: marketplace, auto-update of plugins.
ACCEPTANCE:
- [ ] A new developer can build, sign, and load the sample plugin using only the docs.
VERIFY: fresh-checkout walkthrough transcript
COMMIT: docs(plugins): add plugin SDK documentation and sample
````

> **Phase 9 Gate:** plugins off by default · hostile samples contained · security review signed off.

---

## Phase 10 — Optional Rust services (only if evidence justifies)

> **Entry condition:** a written justification (profiling data or a concrete memory-safety argument) must exist in an ADR before Slice 124 starts. If not justified, **skip Phase 10 entirely**.

### Slice 124 — Rust workspace bootstrap

````text
EXECUTE SLICE 124 — Rust workspace   [Phase 10 | Needs: 011, ADR justification]
SETUP NOTE (RUST): An ADR with profiling/safety evidence must justify this phase before starting. Check the Rust toolchain here and on CI (pin via rust-toolchain.toml). If not justified, skip the phase and record it in HANDOFF.md. Standing rules (Part 3A) apply.
GOAL: An independent, lint-clean Rust workspace integrated with CMake.
INSTRUCTIONS:
1. Create src/rust-services/ Cargo workspace with `rust-toolchain.toml` (pinned stable), committed Cargo.lock, edition 2021+, and `#![forbid(unsafe_code)]` everywhere except the explicit FFI crate.
2. Configure rustfmt, Clippy (`-D warnings`), and `cargo test` as CI jobs.
3. Integrate with CMake via a documented mechanism (Corrosion or an external-project step) behind the AURORA_ENABLE_RUST option; default OFF.
4. Add `cargo-deny` configuration (licenses, bans, advisories) and `cargo-audit` in CI; record Rust dependencies in the license inventory.
5. Ensure the C++ build works unchanged with Rust disabled.
6. Document the toolchain/version policy in docs/contributor/RUST.md.
NOT IN SCOPE: any FFI or worker functionality.
ACCEPTANCE:
- [ ] Rust workspace builds independently and CI checks it; C++-only build unaffected.
VERIFY: `cargo fmt --check && cargo clippy -- -D warnings && cargo test && cargo deny check`
COMMIT: build(rust): add optional Rust workspace
````

### Slice 125 — C ABI boundary

````text
EXECUTE SLICE 125 — Rust C ABI   [Phase 10 | Needs: 124]
SETUP NOTE (RUST): An ADR with profiling/safety evidence must justify this phase before starting. Check the Rust toolchain here and on CI (pin via rust-toolchain.toml). If not justified, skip the phase and record it in HANDOFF.md. Standing rules (Part 3A) apply.
GOAL: A narrow, documented C ABI with no unwinding across the boundary.
INSTRUCTIONS:
1. Create a dedicated `ffi` crate exposing one capability through `extern "C"`: opaque handles, explicit create/destroy, bounded buffers with caller-provided capacity, and numeric error codes.
2. Wrap every entry point in `catch_unwind` so panics become error codes (and set `panic = "abort"` policy decision documented with rationale); no Rust panic may cross the ABI.
3. Generate the C header with cbindgen (checked in or generated deterministically) and wrap it in an idiomatic C++ RAII class.
4. Define ownership rules in docs/architecture/RUST_ABI.md: who allocates/frees every pointer, string encoding (UTF-8, length-delimited, no implicit NUL reliance), thread-safety of each handle.
5. Add C++ integration tests: success, each error code, double-free protection, use-after-destroy returns an error, null/oversized inputs.
6. Run Miri/ASan over the Rust side where feasible and record results.
NOT IN SCOPE: the actual worker logic (Slice 126).
ACCEPTANCE:
- [ ] C++ tests cover success, failure, and lifecycle; no panic crosses the ABI.
VERIFY: `ctest -R rust_abi`; `cargo miri test` (if available)
COMMIT: feat(rust): add narrow C ABI with panic containment
````

### Slice 126 — Rust metadata/index worker

````text
EXECUTE SLICE 126 — Rust worker (benchmark-justified)   [Phase 10 | Needs: 125, 086, 136 (pull forward)]
SETUP NOTE (RUST): An ADR with profiling/safety evidence must justify this phase before starting. Check the Rust toolchain here and on CI (pin via rust-toolchain.toml). If not justified, skip the phase and record it in HANDOFF.md. Standing rules (Part 3A) apply.
GOAL: Move one clearly-scoped task to Rust only if data supports it.
INSTRUCTIONS:
1. Select ONE task (e.g., tag/container header parsing with a safe parser, or directory-walk/fingerprinting) and write the measurable hypothesis (speed, memory, or safety gain) before coding.
2. Implement it in Rust behind the existing C++ interface (`IMetadataExtractor` or the scanner stage interface) so the C++ implementation remains the reference and fallback.
3. Write contract tests shared by both implementations and a differential test comparing outputs on the fixture corpus plus malformed inputs.
4. Benchmark both implementations with the harness (time, peak memory) and record results; if the Rust version doesn't win on the stated hypothesis, document and do not enable it.
5. Keep decoding/playback in the established engine — the worker never touches the hot path.
6. Gate enablement by a build option and a runtime setting; default per the benchmark outcome.
NOT IN SCOPE: playback, rendering, plugin host.
ACCEPTANCE:
- [ ] Contract tests, benchmark comparison, and rationale are documented.
VERIFY: `ctest -R rust_worker`; benchmark report attached
COMMIT: feat(rust): add benchmarked metadata worker
````

### Slice 127 — Rust service cancellation and shutdown

````text
EXECUTE SLICE 127 — Rust cancellation & shutdown   [Phase 10 | Needs: 126]
SETUP NOTE (RUST): An ADR with profiling/safety evidence must justify this phase before starting. Check the Rust toolchain here and on CI (pin via rust-toolchain.toml). If not justified, skip the phase and record it in HANDOFF.md. Standing rules (Part 3A) apply.
GOAL: Deterministic cancellation and clean shutdown with bounded queues.
INSTRUCTIONS:
1. Implement cancellation tokens passed across the ABI; operations poll/observe cancellation and return a Cancelled code promptly.
2. Use bounded work queues with backpressure (reject or block with timeout), and per-task deadlines.
3. Implement graceful shutdown: stop accepting work, cancel in-flight tasks, join threads with a timeout, then report a clear status; handle shutdown during active scans.
4. Ensure no thread outlives the library handle and no callbacks fire after destroy.
5. Write stress tests: 100k enqueues, cancel storms, shutdown under load, repeated create/destroy; run under TSan/Loom where applicable.
6. Document guarantees (and non-guarantees) in RUST_ABI.md.
NOT IN SCOPE: new worker features.
ACCEPTANCE:
- [ ] Stress tests show no deadlock or unbounded accumulation; shutdown is bounded in time.
VERIFY: `ctest -R rust_stress`
COMMIT: feat(rust): add cancellation, bounded queues, graceful shutdown
````

### Slice 128 — Rust supply-chain and CI hardening

````text
EXECUTE SLICE 128 — Rust supply chain   [Phase 10 | Needs: 124]
SETUP NOTE (RUST): An ADR with profiling/safety evidence must justify this phase before starting. Check the Rust toolchain here and on CI (pin via rust-toolchain.toml). If not justified, skip the phase and record it in HANDOFF.md. Standing rules (Part 3A) apply.
GOAL: Make Rust dependencies as auditable as the C++ ones.
INSTRUCTIONS:
1. Vendor or pin crates via `Cargo.lock` + checksum verification; require `--locked` in CI.
2. Add `cargo-vet` or `cargo-crev`-style review policy (or documented manual review) for new dependencies, with a minimal-dependency rule.
3. Add SBOM generation for Rust crates (e.g., CycloneDX) feeding the release SBOM (Slice 150).
4. Add `cargo-geiger`-style unsafe-usage reporting and track the count over time.
5. Configure Dependabot/renovate-equivalent alerts with a documented triage SLA.
6. Document how to reproduce the Rust build offline.
NOT IN SCOPE: publishing crates.
ACCEPTANCE:
- [ ] CI fails on unreviewed/unpinned/advisory-flagged crates; SBOM output exists.
VERIFY: CI run link; `cargo deny check advisories`
COMMIT: ci(rust): add supply-chain checks and SBOM output
````

> **Phase 10 Gate:** Rust enabled only if benchmarks/safety justify it · no panics across ABI · stress tests clean.

---

## Phase 11 — Security, reliability, and performance

### Slice 129 — Threat model

````text
EXECUTE SLICE 129 — Product threat model   [Phase 11 | Needs: 045]
SETUP NOTE (SECURITY): Reuse existing scanners and validators (hand-written Redaction scanner, central validators, boundary/pin checks); do not add a second engine for the same job. libFuzzer needs Clang and runs in Linux CI; MinGW cannot run it. Standing rules (Part 3A) apply.
GOAL: A living threat model with owners and severities.
INSTRUCTIONS:
1. Write docs/security/THREAT_MODEL.md using a structured method (STRIDE or similar) with a data-flow diagram covering file open, subtitle load, playlist import, network streams, library scan, IPC (single-instance), updates, plugins, and Android intents.
2. Enumerate threats: malicious media (parser exploits), subtitle injection (ASS tags, huge fonts), playlist path traversal, URL/SSRF-style abuse, credential leakage, supply chain, update tampering, local privilege issues.
3. For each threat record severity (likelihood x impact), mitigation (existing/planned), residual risk, owner role, and the slice that implements/tests the mitigation.
4. Identify trust boundaries and what runs with which privileges; state the policy that engine/codec CVEs are handled by rapid dependency updates.
5. Define the vulnerability-handling process (links to SECURITY.md), triage SLAs, and backport policy.
6. Schedule a review cadence (each release) and add a checklist item to the release gate.
NOT IN SCOPE: implementing mitigations.
ACCEPTANCE:
- [ ] Every risk has severity, mitigation, and owner.
VERIFY: reviewer sign-off in PR.
COMMIT: docs(security): add threat model
````

### Slice 130 — Secure logging

````text
EXECUTE SLICE 130 — Structured redacting logs   [Phase 11 | Needs: 014, 129]
SETUP NOTE (SECURITY): Reuse existing scanners and validators (hand-written Redaction scanner, central validators, boundary/pin checks); do not add a second engine for the same job. libFuzzer needs Clang and runs in Linux CI; MinGW cannot run it. Standing rules (Part 3A) apply.
GOAL: Useful logs that are safe to share.
INSTRUCTIONS:
1. Implement a file sink with rotation (size/count caps), structured JSON-lines output, and per-category levels configurable at runtime.
2. Implement a central redaction engine: local paths -> hashed/placeholder tokens, URLs -> scheme+host only, credentials/tokens/headers -> `<redacted>`, usernames/home directories scrubbed; redaction applies at the sink, so no call site can bypass it.
3. Default log level is warn in release; debug logs are opt-in and never include sensitive fields even then unless the user explicitly enables "include paths" for a single diagnostic export with a warning.
4. Provide diagnostic export (zip of recent logs + redacted system/engine info + settings with secrets stripped) triggered only by user action, with a preview of contents before saving.
5. Prove redaction with tests: property-based tests over random paths/URLs/credentials, Windows/UNC/file URIs, Unicode, percent-encoded secrets.
6. Ensure engine (mpv) log messages are routed through the same redaction before being stored.
NOT IN SCOPE: remote log upload or telemetry.
ACCEPTANCE:
- [ ] Tests prove sensitive fields are redacted by default; export is user-initiated with preview.
VERIFY: `ctest -R logging_redaction`
COMMIT: feat(security): add redacting structured logging and diagnostic export
````

### Slice 131 — Input hardening for paths, URLs, and archives

````text
EXECUTE SLICE 131 — Untrusted-input hardening   [Phase 11 | Needs: 129]
SETUP NOTE (SECURITY): Reuse existing scanners and validators (hand-written Redaction scanner, central validators, boundary/pin checks); do not add a second engine for the same job. libFuzzer needs Clang and runs in Linux CI; MinGW cannot run it. Standing rules (Part 3A) apply.
GOAL: One audited set of validators used by every entry point.
INSTRUCTIONS:
1. Centralize validators for paths (normalization, traversal, reserved names, length, symlink policy), URLs (scheme allow-list, userinfo, IDN/homograph display, port/host rules), and archive extraction (zip-slip, bombs, symlinks).
2. Audit every call site (CLI, drag-drop, intents, playlists, subtitles, plugins, IPC) and replace ad-hoc checks with the central validators; add a CI grep guard for banned patterns (`system(`, `popen`, `QProcess::startDetached` with user strings, string-built SQL).
3. Ensure all external process launches (if any) use argv arrays and absolute executable paths.
4. Add display-side protection: show full host for URLs and flag lookalike Unicode characters in confirmation prompts.
5. Write an audit table (docs/security/INPUT_AUDIT.md): entry point, validator used, test reference.
6. Add negative tests for each validator with real-world exploit patterns.
NOT IN SCOPE: fuzzing (Slice 132).
ACCEPTANCE:
- [ ] No ad-hoc validation remains at audited entry points; banned-pattern guard in CI.
VERIFY: `ctest -R input_validation`; `tools/scripts/banned-patterns.sh`
COMMIT: feat(security): centralize and audit input validators
````

### Slice 132 — Fuzz critical parsers

````text
EXECUTE SLICE 132 — Fuzz harnesses   [Phase 11 | Needs: 131, 059, 119]
SETUP NOTE (SECURITY): Reuse existing scanners and validators (hand-written Redaction scanner, central validators, boundary/pin checks); do not add a second engine for the same job. libFuzzer needs Clang and runs in Linux CI; MinGW cannot run it. Standing rules (Part 3A) apply.
GOAL: Continuous fuzzing of app-owned parsers only.
INSTRUCTIONS:
1. Add libFuzzer (and optionally AFL++) harnesses for: M3U parser, playlist JSON, settings JSON, plugin manifest, URL/path validators, metadata normalizer, import archive reader, IPC frame decoder.
2. Build the fuzz targets with ASan+UBSan via a dedicated CMake preset; keep them out of release builds.
3. Seed corpora from malformed fixtures (Slices 018, 059, 119) and add dictionaries for structured formats.
4. Add a short bounded fuzz run to CI (e.g., 60 s per target) and a documented path for long-running fuzzing (OSS-Fuzz-style or scheduled job); crashers become regression tests automatically.
5. Document the environment in docs/contributor/FUZZING.md; explicitly do NOT fuzz third-party engine code as if it were ours (report upstream instead).
6. Triage and fix findings in this slice or file issues with reproducers.
NOT IN SCOPE: fuzzing libmpv/FFmpeg internals.
ACCEPTANCE:
- [ ] Fuzz targets compile, seeds include malformed inputs, CI smoke fuzz runs.
VERIFY: `cmake --preset fuzz && ctest --preset fuzz`
COMMIT: test(security): add fuzz harnesses for app-owned parsers
````

### Slice 133 — Sanitizer CI

````text
EXECUTE SLICE 133 — ASan/UBSan/TSan/LSan builds   [Phase 11 | Needs: 012]
SETUP NOTE (SECURITY): Reuse existing scanners and validators (hand-written Redaction scanner, central validators, boundary/pin checks); do not add a second engine for the same job. libFuzzer needs Clang and runs in Linux CI; MinGW cannot run it. Standing rules (Part 3A) apply.
GOAL: Memory and concurrency bugs fail CI.
INSTRUCTIONS:
1. Add CMake presets and CI jobs for ASan+UBSan, TSan, and LSan (where supported) on Linux, plus MSVC ASan on Windows and Apple Clang sanitizers on macOS where practical. Most of this already exists from Phase 2: asan/tsan presets and Linux CI jobs, tracked suppression files. Audit what exists, then add only what is missing (MSVC ASan if a Windows runner is used, macOS only if a runner is used, the nightly extended job).
2. Maintain a minimal, reviewed suppression file; every suppression has an issue link, owner, and expiry date; third-party noise is suppressed narrowly by stack frame.
3. Run the full unit/integration suite and the headless playback harness under sanitizers.
4. Make failures actionable: symbolized stack traces uploaded as artifacts.
5. Document unsupported runner cases (e.g., TSan + Qt event loop limits) and their mitigations.
6. Add a nightly extended-sanitizer job (longer soak) in addition to the PR job.
NOT IN SCOPE: fixing upstream library sanitizer findings.
ACCEPTANCE:
- [ ] CI reports sanitizer results without silently suppressing defects; suppressions are tracked.
VERIFY: CI links for each sanitizer job
COMMIT: ci(quality): add sanitizer jobs
````

### Slice 134 — Static analysis and warnings policy

````text
EXECUTE SLICE 134 — Static analysis CI   [Phase 11 | Needs: 011, 133]
SETUP NOTE (SECURITY): Reuse existing scanners and validators (hand-written Redaction scanner, central validators, boundary/pin checks); do not add a second engine for the same job. libFuzzer needs Clang and runs in Linux CI; MinGW cannot run it. Standing rules (Part 3A) apply.
GOAL: Enforced warning-free code with meaningful analysis.
INSTRUCTIONS:
1. Turn on AURORA_WARNINGS_AS_ERRORS in CI for first-party code; third-party headers are included as system includes. Audit first: warnings-as-errors, clang-tidy (lint.sh), qmllint (0 warnings), the boundary checker, pin checks and action-pin verification already run in CI; add only the missing analyzers (cppcheck or CodeQL, gitleaks, REUSE/SPDX) and document what runs where.
2. Run clang-tidy (full config) and cppcheck or CodeQL on PRs; baseline existing findings with a tracked burn-down rather than a blanket ignore.
3. Add QML lint (`qmllint`) as a failing job, and Android lint + Kotlin detekt/ktlint.
4. Add include-what-you-use or a header-hygiene check and the "forbidden include" guard from Slice 004.
5. Add secret scanning (gitleaks) and license-header (SPDX/REUSE) checks.
6. Document how to run everything locally with one command.
NOT IN SCOPE: rewriting legacy code beyond findings.
ACCEPTANCE:
- [ ] Analysis jobs block merges on new findings; baseline burn-down tracked.
VERIFY: CI run + `tools/scripts/check-all.sh`
COMMIT: ci(quality): enforce static analysis and warning policy
````

### Slice 135 — Crash and error recovery

````text
EXECUTE SLICE 135 — Engine failure recovery   [Phase 11 | Needs: 031, 092]
SETUP NOTE (SECURITY): Reuse existing scanners and validators (hand-written Redaction scanner, central validators, boundary/pin checks); do not add a second engine for the same job. libFuzzer needs Clang and runs in Linux CI; MinGW cannot run it. Standing rules (Part 3A) apply.
GOAL: Failures never corrupt state, and nothing phones home.
INSTRUCTIONS:
1. Implement an engine supervisor: detect engine failure/hang (watchdog on command responsiveness), reset state machine to Error/Idle, recreate the engine with backoff, and restore position where possible.
2. Cap automatic retries per item and per session; escalate to a clear user message with Retry/Choose another/Open diagnostics.
3. Make all persistence crash-safe: atomic settings writes, SQLite WAL + transactional updates, position flush on a timer; verify with kill -9 tests.
4. Add an opt-in local crash handler producing a LOCAL minidump/backtrace file with redaction; nothing is transmitted — the user chooses whether to attach it to a bug report.
5. Add fault injection (engine crash, hang, OOM simulation, disk full, read-only profile dir) to the test harness.
6. Tests assert no DB corruption or settings loss after each injected failure and that the UI remains responsive.
NOT IN SCOPE: automatic crash upload or any telemetry.
ACCEPTANCE:
- [ ] Injected engine failures don't corrupt app state or database; no network activity from crash handling.
VERIFY: `ctest -R fault_injection`
COMMIT: feat(reliability): add engine supervision and crash-safe recovery
````

### Slice 136 — Benchmark harness

````text
EXECUTE SLICE 136 — Reproducible benchmarks   [Phase 11 | Needs: 044]
SETUP NOTE (PERF): Benchmarks run on this PC with the hardware recorded; shared CI runners are never a performance gate. Use the Qt Quick profiler for UI work. Android measurements are BLOCKED until a device exists. Soak runs go overnight on this PC with user approval; CI runs a short seeded version. Standing rules (Part 3A) apply.
GOAL: Measurement infrastructure; no marketing claims generated.
INSTRUCTIONS:
1. Build tools/benchmarks/ with scenarios: cold launch, time-to-first-frame, file-open latency, seek latency distribution, steady-state CPU/memory, dropped frames, UI scroll/interaction latency, battery (where measurable), library scan throughput.
2. Record environment metadata automatically: CPU/GPU, OS/build, driver versions, display, power plan, build type, commit hash, media fixture ids, settings.
3. Output machine-readable JSON plus a markdown summary; store baselines in a separate benchmarks repo/branch, not in the main source tree if large.
4. Implement statistical hygiene: warm-up runs, N repetitions, median/p95/p99, variance reporting, outlier flags; fail comparisons only past a defined noise threshold.
5. Add a regression-compare tool (`bench-compare`) and an optional CI job on dedicated hardware; never run on shared noisy runners as a gate.
6. Prohibit auto-generated comparative claims: reports include a banner "measurements, not marketing".
NOT IN SCOPE: optimization (Slices 137–138).
ACCEPTANCE:
- [ ] Results reproducible within a stated variance; metadata captured.
VERIFY: `tools/benchmarks/run.sh --all && tools/benchmarks/compare.py`
COMMIT: feat(perf): add reproducible benchmark harness
````

### Slice 137 — UI profiling and optimization

````text
EXECUTE SLICE 137 — QML/UI performance   [Phase 11 | Needs: 136, 090]
SETUP NOTE (PERF): Benchmarks run on this PC with the hardware recorded; shared CI runners are never a performance gate. Use the Qt Quick profiler for UI work. Android measurements are BLOCKED until a device exists. Soak runs go overnight on this PC with user approval; CI runs a short seeded version. Standing rules (Part 3A) apply.
GOAL: Fix only measured UI hotspots.
INSTRUCTIONS:
1. Profile with Qt Quick Profiler / QML scene-graph tracing: binding evaluation counts, scene-graph render time, model reset frequency, image decode, startup time.
2. Establish baselines for cold launch, library scroll, queue insert, and idle CPU during playback.
3. Optimize only top hotspots: remove binding churn, batch model updates, use `Loader`/lazy instantiation, cache layouts, reduce overdraw, move work off the UI thread.
4. Preserve accessibility and behavior (re-run a11y and UI tests after each optimization).
5. Record before/after data for each change in docs/perf/UI_PROFILE.md with the exact commands.
6. Add performance regression guards (thresholds with tolerance) to the benchmark compare job.
NOT IN SCOPE: speculative micro-optimizations without data.
ACCEPTANCE:
- [ ] Before/after data included; regression and a11y tests pass.
VERIFY: `tools/benchmarks/run.sh --ui` before/after
COMMIT: perf(ui): optimize measured QML hotspots
````

### Slice 138 — Playback profiling and optimization

````text
EXECUTE SLICE 138 — Playback performance tuning   [Phase 11 | Needs: 136, 104]
SETUP NOTE (PERF): Benchmarks run on this PC with the hardware recorded; shared CI runners are never a performance gate. Use the Qt Quick profiler for UI work. Android measurements are BLOCKED until a device exists. Soak runs go overnight on this PC with user approval; CI runs a short seeded version. Standing rules (Part 3A) apply.
GOAL: Tune buffering and pipeline settings with evidence only.
INSTRUCTIONS:
1. Profile representative matrix: 1080p/4K x H.264/HEVC/AV1/VP9 x HW/SW decode x 24/30/60 fps on reference hardware per platform.
2. Measure dropped frames, A/V sync drift, CPU/GPU usage, memory, time-to-first-frame, and seek latency; identify the worst cases first.
3. Evaluate engine options (cache sizes, `video-sync`, `vo` choice, `gpu-api`, framedrop policy, demuxer readahead) one variable at a time; adopt a change only when it improves the target metric without regressing others.
4. Verify no starvation or sync regressions on slow storage and network sources.
5. Document accepted/rejected tunings with data in docs/perf/PLAYBACK_PROFILE.md.
6. Add the playback regression suite to the benchmark job.
NOT IN SCOPE: engine source modifications.
ACCEPTANCE:
- [ ] Benchmark report and playback regression suite pass; every tuning has data.
VERIFY: `tools/benchmarks/run.sh --playback`
COMMIT: perf(playback): apply evidence-based tuning
````

### Slice 139 — Memory and cache budgets

````text
EXECUTE SLICE 139 — Budgets & bounded eviction   [Phase 11 | Needs: 091, 138]
SETUP NOTE (PERF): Benchmarks run on this PC with the hardware recorded; shared CI runners are never a performance gate. Use the Qt Quick profiler for UI work. Android measurements are BLOCKED until a device exists. Soak runs go overnight on this PC with user approval; CI runs a short seeded version. Standing rules (Part 3A) apply.
GOAL: Every cache and queue has a defined ceiling.
INSTRUCTIONS:
1. Inventory all caches/queues: thumbnail cache, metadata cache, scan queues, engine demux cache, log buffers, UI image caches, event queues.
2. Define per-platform budgets (desktop vs low-RAM Android) with settings overrides and sane defaults; respond to OS memory-pressure signals (Android `onTrimMemory`) by shrinking caches.
3. Implement bounded eviction (LRU/size-based) with accounting counters exposed in diagnostics.
4. Add assertions/alerts in debug builds when a budget is exceeded.
5. Write a long-session test (e.g., 8 hours simulated: repeated opens, scans, seeks, thumbnails) tracking RSS/heap and asserting bounded growth.
6. Document budgets in docs/perf/BUDGETS.md.
NOT IN SCOPE: engine-internal memory changes.
ACCEPTANCE:
- [ ] Long-session test demonstrates bounded growth under defined conditions.
VERIFY: `ctest -R memory_budget`
COMMIT: perf(core): add cache budgets and bounded eviction
````

### Slice 140 — Battery and background policy

````text
EXECUTE SLICE 140 — Background & power policy   [Phase 11 | Needs: 067, 083, 139]
SETUP NOTE (PERF): Benchmarks run on this PC with the hardware recorded; shared CI runners are never a performance gate. Use the Qt Quick profiler for UI work. Android measurements are BLOCKED until a device exists. Soak runs go overnight on this PC with user approval; CI runs a short seeded version. Standing rules (Part 3A) apply.
GOAL: Do nothing when nothing is needed.
INSTRUCTIONS:
1. Audit all timers, watchers, animations, and background threads; each must have an owner and a stop condition tied to app/playback/visibility state.
2. Implement an `AppActivity` state (Foreground-Playing, Foreground-Idle, Background-Audio, Background-Idle) that gates scans, thumbnailing, visualization, stats polling, and UI animations.
3. Measure Android background/foreground energy (Battery Historian/dumpsys) and desktop idle CPU/wakeups (powertop/Instruments/ETW) before and after.
4. Respect OS battery-saver/low-power modes: pause scans and thumbnails; reduce visualization.
5. Document measurements and policy in docs/perf/POWER.md.
6. Tests: with a fake activity source, assert components stop and resume correctly; no timers firing when idle.
NOT IN SCOPE: hardware-specific tuning.
ACCEPTANCE:
- [ ] Measurements and policies documented; playback remains correct; idle wakeups near zero.
VERIFY: `ctest -R activity_policy` + measurement attachments
COMMIT: perf(power): enforce background and battery policy
````

### Slice 141 — Soak and long-running tests

````text
EXECUTE SLICE 141 — Soak testing   [Phase 11 | Needs: 133, 139]
SETUP NOTE (PERF): Benchmarks run on this PC with the hardware recorded; shared CI runners are never a performance gate. Use the Qt Quick profiler for UI work. Android measurements are BLOCKED until a device exists. Soak runs go overnight on this PC with user approval; CI runs a short seeded version. Standing rules (Part 3A) apply.
GOAL: Catch leaks and drift that short tests miss.
INSTRUCTIONS:
1. Build a soak runner executing randomized, seeded user-action sequences (open, seek, track switch, queue ops, fullscreen toggles, device change) against the headless and GUI builds.
2. Run for >= 24 h nightly on dedicated hardware (or 8 h on CI) while sampling memory, handles/FDs, thread count, and DB size.
3. Fail on monotonic growth beyond thresholds, crashes, hangs (watchdog), or A/V sync drift above tolerance.
4. Save the seed and action log so any failure is reproducible with one command.
5. Integrate with sanitizers (ASan soak) on a weekly schedule.
6. Document triage procedure and triage results in docs/qa/SOAK.md.
NOT IN SCOPE: fuzzing (Slice 132).
ACCEPTANCE:
- [ ] A 24 h soak passes with bounded growth; failures are reproducible from a seed.
VERIFY: `tools/scripts/soak.sh --hours 24 --seed <n>`
COMMIT: test(reliability): add seeded soak test runner
````

### Slice 142 — Dependency vulnerability and license gate

````text
EXECUTE SLICE 142 — Supply-chain CI gate   [Phase 11 | Needs: 003, 030, 128]
SETUP NOTE (SECURITY): Reuse existing scanners and validators (hand-written Redaction scanner, central validators, boundary/pin checks); do not add a second engine for the same job. libFuzzer needs Clang and runs in Linux CI; MinGW cannot run it. Standing rules (Part 3A) apply.
GOAL: New dependencies and CVEs surface automatically.
INSTRUCTIONS:
1. Generate a dependency inventory (C/C++ via lock/manifest, Gradle, Cargo, Python dev tools) with SPDX license ids and versions on every PR.
2. Scan against vulnerability databases (OSV/NVD) including libmpv, FFmpeg, Qt, SQLite, and codec libraries; configure alerting thresholds.
3. Fail CI on: unpinned versions, unknown licenses, license-policy violations (per Slice 003 outcome), and critical/high unresolved CVEs without a documented waiver.
4. Implement a waiver file with owner, rationale, and expiry date; expired waivers fail CI.
5. Define the emergency-update procedure for engine/codec CVEs (build, test, release in N days).
6. Document the process in docs/contributor/SUPPLY_CHAIN.md.
NOT IN SCOPE: SBOM publication (Slice 150).
ACCEPTANCE:
- [ ] CI blocks on unreviewed licenses/CVEs; waivers expire.
VERIFY: CI run with an injected known-vulnerable test dependency failing
COMMIT: ci(security): add dependency vulnerability and license gate
````

> **Phase 11 Gate:** sanitizer, fuzz, static-analysis, and soak jobs green · budgets and benchmarks documented · threat model reviewed.

---

## Phase 12 — Localization, documentation, and polish

### Slice 143 — Localization infrastructure

````text
EXECUTE SLICE 143 — i18n/l10n infrastructure   [Phase 12 | Needs: 057]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply. Verify lupdate/lrelease availability in the installed Qt (MSYS2) and in the CI aqt install; do not assume tool names.
GOAL: No hard-coded user-facing strings; plural-safe, extractable translations.
INSTRUCTIONS:
1. Adopt Qt's translation workflow (`qsTr`/`tr`, `lupdate`/`lrelease`, `.ts` files) wired into CMake (`qt_add_translations`); source language is English.
2. Replace hard-coded UI strings in targeted modules with translatable strings with translator comments and disambiguation contexts; use plural forms (`%n`) instead of string concatenation.
3. Add a language selector (System default + available languages) applied live or on restart (documented), persisted in settings.
4. Ensure error message keys (Slice 013/056) route through the translation system.
5. Add a lint/check that flags hard-coded user-visible literals in QML/C++ UI modules (allow-list for non-UI strings).
6. Format dates, numbers, durations, and file sizes via locale-aware APIs; test with 3 locales.
NOT IN SCOPE: producing translations (Slice 144).
ACCEPTANCE:
- [ ] Strings extractable; no hard-coded user-facing strings remain in targeted modules.
VERIFY: `cmake --build build --target update_translations`; `tools/scripts/check-hardcoded-strings.sh`
COMMIT: feat(i18n): add Qt translation workflow and language selection
````

### Slice 144 — First translation and locale tests

````text
EXECUTE SLICE 144 — Translation workflow & locale tests   [Phase 12 | Needs: 143]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: Community-ready translation process with regression tests.
INSTRUCTIONS:
1. Add one complete non-English translation (e.g., a language with long words such as German) and one pseudo-locale (expanded/accented text) for layout testing.
2. Add an RTL locale test (Arabic/Hebrew): verify layout mirroring, control order, scrubber direction policy (media timelines typically stay LTR — document the decision), and bidi text in titles/subtitles.
3. Test Unicode paths, filenames with combining marks, emoji, and mixed-script titles through open, display, and library search.
4. Write docs/contributor/TRANSLATING.md (tools, workflow, string freeze policy, quality review) and choose a hosting approach (Weblate/Crowdin/PO via PRs).
5. Add a CI check: translations compile, no missing placeholders, no broken plural forms.
6. Add screenshot/geometry tests for the longest strings at the smallest window size.
NOT IN SCOPE: machine translation without review.
ACCEPTANCE:
- [ ] Translation instructions and locale regression tests exist and pass.
VERIFY: `ctest -R locale`
COMMIT: feat(i18n): add first translation and locale regression tests
````

### Slice 145 — Onboarding and in-app help

````text
EXECUTE SLICE 145 — First-run & help   [Phase 12 | Needs: 057, 052]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: Minimal onboarding that never blocks playback.
INSTRUCTIONS:
1. Implement a skippable first-run sheet (max 3 steps): how to open media, key controls/gestures, and privacy summary (what is stored, that nothing is sent).
2. No accounts, no upsells, no network calls; first-run state stored locally and resettable.
3. Add in-app help: shortcut cheat-sheet (generated from the registry), file access explanation (SAF/bookmarks/portals), and links to local docs.
4. Provide contextual empty-state help and "What's new" notes loaded from bundled files (not network).
5. Verify the entire flow is keyboard/screen-reader accessible and respects reduced motion.
6. Test: skip at each step, opening media during onboarding, relaunch behavior.
NOT IN SCOPE: video tutorials, tours with spotlight animations.
ACCEPTANCE:
- [ ] Onboarding can be skipped and never blocks local playback.
VERIFY: `ctest -R onboarding`
COMMIT: feat(ui): add skippable onboarding and in-app help
````

### Slice 146 — User manual

````text
EXECUTE SLICE 146 — User documentation   [Phase 12 | Needs: 145]
SETUP NOTE (POST-MVP): Documentation/process slice; no code unless stated. Standing rules (Part 3A) apply.
GOAL: Docs that match the shipped UI exactly.
INSTRUCTIONS:
1. Write docs/user/: Install (per platform), Quick start, Supported formats (qualified by build — generated from a build-info manifest, never hand-wavy), Playback controls, Subtitles, Audio, Library, Settings, Privacy, Troubleshooting, Uninstall and data removal.
2. Generate shortcut, CLI, and data-location pages from source (Slices 025, 052, 079) to prevent drift.
3. Add a troubleshooting decision tree (no video, no audio, stutter, HW decode issues, Android file access) tied to diagnostics features.
4. Review every step against a clean build on each platform; attach screenshots with a refresh script.
5. Run a readability pass and have a non-developer follow the install and first-play instructions.
6. Add a docs link check in CI.
NOT IN SCOPE: marketing website.
ACCEPTANCE:
- [ ] Instructions match the current UI and builds; link check passes.
VERIFY: `tools/scripts/check-docs.sh`
COMMIT: docs(user): add user manual
````

### Slice 147 — Developer documentation

````text
EXECUTE SLICE 147 — Developer documentation   [Phase 12 | Needs: 146]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: A fresh contributor can build and contribute.
INSTRUCTIONS:
1. Consolidate per-platform build guides (Windows, macOS, Linux, Android), dependency setup, test running, debugging (breakpoints, sanitizer, mpv logs), and profiling.
2. Document architecture for contributors: module map, engine contract, threading, QML bridge, catalog schema, Rust boundary (if present), plugin host (if present).
3. Write the contribution workflow: picking issues, slice/PR size, commit conventions, review checklist, ADR process, release cadence.
4. Provide a devcontainer/Docker build for Linux to minimize setup friction and a script to verify the environment (`tools/scripts/doctor`).
5. Have a person unfamiliar with the repo follow the docs on a clean machine; fix every gap found and record the session.
6. Add a docs freshness check: build commands in docs are executed in CI where practical.
NOT IN SCOPE: new features.
ACCEPTANCE:
- [ ] A fresh contributor can build at least one target using only the documented steps.
VERIFY: clean-machine walkthrough transcript
COMMIT: docs(contributor): add developer documentation
````

### Slice 148 — Design polish and motion

````text
EXECUTE SLICE 148 — Visual & motion polish   [Phase 12 | Needs: 046, 055]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: Consistency and calm — nothing that obscures playback.
INSTRUCTIONS:
1. Audit visual consistency against tokens: spacing, typography, icon sizes, corner radii, elevation, color roles across all screens and themes.
2. Audit motion: durations/easings from tokens, no animation > ~250 ms in core controls, no motion over the video surface beyond fades, and full reduced-motion compliance (system setting + app setting).
3. Verify focus states, hover/pressed/disabled states, loading skeletons, and empty states on every screen.
4. Review perceived performance: avoid layout shifts, ensure instant feedback (< 100 ms) for every control.
5. Produce a UI review checklist (docs/qa/UI_REVIEW.md) and run it on all screens at 3 sizes x 3 themes x 2 platforms.
6. Fix findings; defer non-critical items to issues with severity.
NOT IN SCOPE: rebranding, new features.
ACCEPTANCE:
- [ ] UI review checklist passes and reduced-motion mode works everywhere.
VERIFY: checklist attached; `ctest -R reduced_motion`
COMMIT: feat(ui): polish visuals and enforce motion policy
````

### Slice 149 — Accessibility audit, round 2

````text
EXECUTE SLICE 149 — Accessibility audit 2   [Phase 12 | Needs: 148, 117]
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
GOAL: Verify the complete app, not just the player screen.
INSTRUCTIONS:
1. Re-audit all screens (library, preferences, plugins, onboarding, dialogs, Android) against WCAG 2.2 AA relevant criteria and platform guidelines.
2. Test with real assistive tech: NVDA + Narrator, VoiceOver (macOS), Orca, TalkBack, plus keyboard-only and switch-access flows; record scripts and results.
3. Verify text scaling (up to 200%), high-contrast themes, color-blind-safe status indicators (never color alone), and touch target sizes.
4. Check captions/subtitle accessibility defaults and audio-description track selectability.
5. Fix all critical and high findings; schedule medium/low with owners.
6. Publish docs/user/ACCESSIBILITY.md describing supported features and known gaps honestly.
NOT IN SCOPE: formal conformance certification claims.
ACCEPTANCE:
- [ ] No unresolved critical/high accessibility findings; gaps documented honestly.
VERIFY: audit report docs/qa/A11Y_AUDIT_2.md
COMMIT: feat(a11y): complete second accessibility audit and fixes
````

> **Phase 12 Gate:** docs verified on clean machines · translations + RTL tests pass · a11y round 2 clean.

---

## Phase 13 — Release engineering

### Slice 150 — Dependency, SBOM, and notices audit

````text
EXECUTE SLICE 150 — SBOM & third-party notices   [Phase 13 | Needs: 142, 128]
SETUP NOTE (RELEASE): No certificates or accounts exist. Dry-run signing with throwaway test certificates only; never request or store secrets in the repo or chat. Items needing user accounts (Authenticode, Apple Developer ID, Play signing) are BLOCKED until provided via CI secrets. Slice 157 also needs the license decision (003), the name/trademark check (002), and an LGPL/GPL audit of the actual mpv/ffmpeg binaries shipped (MSYS2 builds may carry GPL components; verify). Standing rules (Part 3A) apply.
GOAL: Every shipped binary is accounted for.
INSTRUCTIONS:
1. Generate an SBOM (SPDX and/or CycloneDX) for each release artifact (per platform/ABI), including transitive native dependencies, fonts, and icons.
2. Generate THIRD_PARTY_NOTICES.md from the inventory with license texts, copyright lines, and source-offer/source-link statements where required (LGPL/GPL components).
3. Verify actual binaries against the inventory (e.g., scan bundled DLLs/dylibs/.so files and Android libs) — fail if an unlisted library ships.
4. Re-confirm the final build flags of libmpv/FFmpeg and any GPL implications against the chosen project license; escalate unresolved items to counsel.
5. Attach SBOM + notices to the release candidate and include an in-app "Open-source licenses" screen.
6. Run the vulnerability scan against the SBOM and resolve or waive findings (with expiry).
NOT IN SCOPE: legal sign-off (human responsibility).
ACCEPTANCE:
- [ ] SBOM and notices attached to the RC; no unlisted binaries.
VERIFY: `tools/license-audit/verify-artifacts.sh`
COMMIT: chore(release): add SBOM and third-party notices generation
````

### Slice 151 — Reproducible build investigation

````text
EXECUTE SLICE 151 — Build reproducibility   [Phase 13 | Needs: 150]
SETUP NOTE (RELEASE): No certificates or accounts exist. Dry-run signing with throwaway test certificates only; never request or store secrets in the repo or chat. Items needing user accounts (Authenticode, Apple Developer ID, Play signing) are BLOCKED until provided via CI secrets. Slice 157 also needs the license decision (003), the name/trademark check (002), and an LGPL/GPL audit of the actual mpv/ffmpeg binaries shipped (MSYS2 builds may carry GPL components; verify). Standing rules (Part 3A) apply.
GOAL: Understand and reduce nondeterminism.
INSTRUCTIONS:
1. Pin toolchains, SDKs, dependency versions/hashes, and container images by digest; build in a clean, documented environment.
2. Remove obvious nondeterminism: embedded timestamps (`SOURCE_DATE_EPOCH`), absolute paths (`-ffile-prefix-map`), file ordering, random ids, debug path leakage.
3. Build twice from clean checkouts (different machines/paths if possible) and diff artifacts with `diffoscope`; classify each difference (fixable / platform-inherent such as signing).
4. Fix what is practical; document the rest in docs/release/REPRODUCIBILITY.md with the known limits per platform.
5. Add a CI job comparing two builds for the Linux target and reporting the diff summary.
6. Publish the exact build recipe so third parties can attempt verification.
NOT IN SCOPE: bit-for-bit guarantees on all platforms.
ACCEPTANCE:
- [ ] Two clean builds compared; every difference explained.
VERIFY: `tools/release/repro-check.sh`
COMMIT: build(release): improve and document build reproducibility
````

### Slice 152 — Signing and notarization strategy

````text
EXECUTE SLICE 152 — Release signing   [Phase 13 | Needs: 073, 075, 077, 062]
SETUP NOTE (RELEASE): No certificates or accounts exist. Dry-run signing with throwaway test certificates only; never request or store secrets in the repo or chat. Items needing user accounts (Authenticode, Apple Developer ID, Play signing) are BLOCKED until provided via CI secrets. Slice 157 also needs the license decision (003), the name/trademark check (002), and an LGPL/GPL audit of the actual mpv/ffmpeg binaries shipped (MSYS2 builds may carry GPL components; verify). Standing rules (Part 3A) apply.
GOAL: A secure, documented signing procedure; keys never in the repo.
INSTRUCTIONS:
1. Document signing for each platform: Windows (Authenticode/MSIX with HSM or cloud signing), macOS (Developer ID + notarization + stapling), Linux (GPG-signed repos/Flatpak signatures), Android (Play App Signing / upload key, v2/v3 signatures).
2. Define key custody: who holds keys, hardware tokens/HSMs, backup and rotation, revocation plan, and compromise response.
3. Implement CI signing via protected environments/OIDC with least-privilege secrets; signing only on tagged release builds from protected branches, with required approvals.
4. Add a verify-signature step to the release pipeline (`signtool verify`, `spctl`, `apksigner verify`, `gpg --verify`).
5. Add secret-scanning and a pre-release check that no signing material exists in the repo or logs.
6. Write the incident procedure for a leaked key.
NOT IN SCOPE: purchasing certificates, store listings.
ACCEPTANCE:
- [ ] Secure release procedure and secret-storage requirements documented and dry-run tested.
VERIFY: dry-run signing on a test certificate + verify output
COMMIT: docs(release): add signing strategy and CI signing pipeline
````

### Slice 153 — Installer upgrade and uninstall tests

````text
EXECUTE SLICE 153 — Install/upgrade/uninstall matrix   [Phase 13 | Needs: 152]
SETUP NOTE (RELEASE): No certificates or accounts exist. Dry-run signing with throwaway test certificates only; never request or store secrets in the repo or chat. Items needing user accounts (Authenticode, Apple Developer ID, Play signing) are BLOCKED until provided via CI secrets. Slice 157 also needs the license decision (003), the name/trademark check (002), and an LGPL/GPL audit of the actual mpv/ffmpeg binaries shipped (MSYS2 builds may carry GPL components; verify). Standing rules (Part 3A) apply.
GOAL: Data retention and upgrade paths verified on every platform.
INSTRUCTIONS:
1. Define the user-data retention policy: what uninstall removes, what it keeps (and offers to remove), and where data lives (reference DATA_LOCATIONS.md).
2. Test on clean VMs: fresh install, upgrade from N-1 (and N-2), downgrade attempt policy (block or warn), repair, uninstall with and without data removal, reinstall.
3. Verify DB/settings migrations during upgrade, including interrupted upgrades (power loss simulation) and rollback behavior.
4. Verify file associations, shortcuts, and registrations are added/removed cleanly; Android update preserves data and handles permission changes.
5. Automate as much as practical (VM snapshots, scripted installers) and record a results table per platform/OS version.
6. Include the retention policy in the user docs.
NOT IN SCOPE: auto-update mechanism (Slice 154).
ACCEPTANCE:
- [ ] Test report and data-retention policy are included in the RC.
VERIFY: docs/qa/INSTALL_MATRIX.md results
COMMIT: test(release): add installer upgrade and uninstall matrix
````

### Slice 154 — Update-check design (opt-in)

````text
EXECUTE SLICE 154 — Update notification design   [Phase 13 | Needs: 152, 129]
SETUP NOTE (RELEASE): No certificates or accounts exist. Dry-run signing with throwaway test certificates only; never request or store secrets in the repo or chat. Items needing user accounts (Authenticode, Apple Developer ID, Play signing) are BLOCKED until provided via CI secrets. Slice 157 also needs the license decision (003), the name/trademark check (002), and an LGPL/GPL audit of the actual mpv/ffmpeg binaries shipped (MSYS2 builds may carry GPL components; verify). Standing rules (Part 3A) apply.
GOAL: Privacy-preserving, tamper-resistant updates — or none.
INSTRUCTIONS:
1. Decide the update strategy per channel: package managers/stores for most platforms; optional in-app "check for updates" that only notifies (no silent install).
2. If an in-app check exists: opt-in, off by default, a single static signed metadata file fetched over HTTPS, no identifiers, no IP-based tracking promises overstated; show exactly what is requested.
3. Verify update metadata signatures with a pinned public key (with rotation plan) and defend against rollback/freeze attacks (version + expiry fields, TUF-style principles).
4. Never auto-execute downloaded code; direct the user to the signed installer/store.
5. Write the ADR and threat-model entries; add tests for tampered, expired, and downgraded metadata.
6. Document the behavior prominently in the privacy docs.
NOT IN SCOPE: background updaters, delta updates.
ACCEPTANCE:
- [ ] Opt-in, signed, rollback-resistant check implemented or explicitly deferred via ADR; tests pass.
VERIFY: `ctest -R update_metadata`
COMMIT: feat(release): add opt-in signed update notification
````

### Slice 155 — Release-candidate quality gate

````text
EXECUTE SLICE 155 — RC gate   [Phase 13 | Needs: 150, 153, 129, 149]
SETUP NOTE (RELEASE): No certificates or accounts exist. Dry-run signing with throwaway test certificates only; never request or store secrets in the repo or chat. Items needing user accounts (Authenticode, Apple Developer ID, Play signing) are BLOCKED until provided via CI secrets. Slice 157 also needs the license decision (003), the name/trademark check (002), and an LGPL/GPL audit of the actual mpv/ffmpeg binaries shipped (MSYS2 builds may carry GPL components; verify). Standing rules (Part 3A) apply.
GOAL: An automated gate that blocks release on critical failures.
INSTRUCTIONS:
1. Define the gate checklist: CI green on all platforms, full test suite, sanitizer/fuzz/static jobs, supported-platform smoke tests, license audit + SBOM, security review (threat-model delta), performance report vs baseline, accessibility check, known-issues list, release notes.
2. Implement the gate as a CI workflow aggregating required checks and artifacts; a missing artifact fails the gate.
3. Define severity policy: any open critical/high bug, crash-on-launch, data-loss, or license/security blocker fails the release; waivers need named approval.
4. Add a manual sign-off section (QA, security, license, release manager) stored with the release.
5. Add a dry-run RC build from main and record a "gate report" artifact.
6. Document the process in docs/release/RC_GATE.md.
NOT IN SCOPE: actual publishing.
ACCEPTANCE:
- [ ] Gate is automated where practical and explicitly blocks release on critical failures.
VERIFY: gate workflow run with an injected failing check blocking promotion
COMMIT: ci(release): add release-candidate quality gate
````

### Slice 156 — Issue templates and release notes

````text
EXECUTE SLICE 156 — Templates & release-note structure   [Phase 13 | Needs: 130, 107]
SETUP NOTE (RELEASE): No certificates or accounts exist. Dry-run signing with throwaway test certificates only; never request or store secrets in the repo or chat. Items needing user accounts (Authenticode, Apple Developer ID, Play signing) are BLOCKED until provided via CI secrets. Slice 157 also needs the license decision (003), the name/trademark check (002), and an LGPL/GPL audit of the actual mpv/ffmpeg binaries shipped (MSYS2 builds may carry GPL components; verify). Standing rules (Part 3A) apply.
GOAL: Actionable reports without collecting sensitive data.
INSTRUCTIONS:
1. Add issue forms: Bug report, Feature request, Playback compatibility report, Security report (pointing to private channel), Translation issue.
2. Compatibility template fields: OS/version, GPU/driver, audio device, app version/build, codec/container (from the stats overlay "copy diagnostics"), HW decode state, reproducible steps — with explicit "do not paste personal paths/URLs/credentials" guidance.
3. Add PR template with checklists (tests, docs, license, ADR, a11y, strings).
4. Define release-notes structure: Highlights, Fixes, Features, Known limitations, Dependency/security updates, Platform notes; generate drafts from conventional commits.
5. Add labels taxonomy and triage automation guidance (area/platform/severity).
6. Review templates with a test reporter to verify the data collected is useful and non-sensitive.
NOT IN SCOPE: telemetry or automated report upload.
ACCEPTANCE:
- [ ] Templates collect useful diagnostics without requiring sensitive personal information.
VERIFY: dry-run issues created from each template
COMMIT: docs(community): add issue templates and release-note structure
````

### Slice 157 — MVP release

````text
EXECUTE SLICE 157 — MVP release   [Phase 13 | Needs: 155, 156, all MVP slices]
SETUP NOTE (RELEASE): No certificates or accounts exist. Dry-run signing with throwaway test certificates only; never request or store secrets in the repo or chat. Items needing user accounts (Authenticode, Apple Developer ID, Play signing) are BLOCKED until provided via CI secrets. Slice 157 also needs the license decision (003), the name/trademark check (002), and an LGPL/GPL audit of the actual mpv/ffmpeg binaries shipped (MSYS2 builds may carry GPL components; verify). Standing rules (Part 3A) apply.
GOAL: Publish only when every MVP criterion is met.
INSTRUCTIONS:
1. Walk the MVP must-have list (blueprint §1.3) item by item and attach evidence (test, doc, or artifact) for each; any unmet item blocks the release.
2. Tag the release with semantic versioning; build artifacts from the tag on protected CI; sign and verify them per Slice 152.
3. Publish platform artifacts (Windows installer + portable, macOS DMG, Linux packages, Android APK/AAB), source archive, SHA-256 checksums, signatures, THIRD_PARTY_NOTICES, SBOM, and docs.
4. Publish release notes with honest known limitations and supported-format statements per build; include benchmark results only with full methodology and conditions.
5. Run a post-publish verification: download artifacts, verify checksums/signatures, install, and play a fixture on each platform.
6. Confirm the final name/trademark review and license decision are resolved (or release as pre-release/beta under the codename with disclosure).
NOT IN SCOPE: marketing claims, comparisons to other players without published methodology.
ACCEPTANCE:
- [ ] Release checklist signed off; artifacts verified; no unsupported "beats VLC" claims anywhere.
VERIFY: `tools/release/verify-published.sh <tag>`
COMMIT: chore(release): publish MVP v<version>
````

> **Phase 13 Gate (release):** all MVP criteria evidenced · artifacts verified post-publish.

---

## Phase 14 — Post-MVP validation and roadmap

### Slice 158 — Compatibility feedback pipeline

````text
EXECUTE SLICE 158 — User-submitted compatibility reports   [Phase 14 | Needs: 157]
SETUP NOTE (POST-MVP): Documentation/process slice; no code unless stated. Standing rules (Part 3A) apply.
GOAL: Learn from real hardware without telemetry.
INSTRUCTIONS:
1. Add an in-app "Report a playback problem" flow that builds a redacted diagnostic bundle locally and shows the exact contents before anything leaves the device.
2. Delivery is a user action only: save to file, copy to clipboard, or open a prefilled issue form in the browser; no automatic transmission.
3. Provide redaction controls (paths, titles, URLs, device names) with safe defaults and a preview diff of what was removed.
4. Build a compatibility database format (anonymized, manually curated) mapping codec/container/GPU/OS to known results for the docs.
5. State clearly in the UI and privacy docs what is included and that nothing is sent without action.
6. Tests: redaction completeness on crafted sensitive samples, preview accuracy.
NOT IN SCOPE: automatic telemetry, crash upload.
ACCEPTANCE:
- [ ] Flow explains what is sent and requires user action; redaction verified.
VERIFY: `ctest -R compat_report`
COMMIT: feat(feedback): add privacy-respecting compatibility reporting
````

### Slice 159 — Feature-request prioritization

````text
EXECUTE SLICE 159 — Triage rubric & ranked backlog   [Phase 14 | Needs: 157]
SETUP NOTE (POST-MVP): Documentation/process slice; no code unless stated. Standing rules (Part 3A) apply.
GOAL: Core quality outranks feature popularity.
INSTRUCTIONS:
1. Define a scoring rubric: user impact, playback reliability impact, platform coverage, maintenance cost, security/privacy risk, alignment with principles; weights documented.
2. Apply it to the backlog (feature requests, known limitations, deferred ideas such as casting, sync, AI features) and publish a ranked list with rationale.
3. Encode hard rules: reliability, security, and accessibility regressions outrank new features; any feature requiring a new network capability needs a threat model first.
4. Define criteria for AI/ML features: optional, local-first, never a playback dependency, separately scoped ADR, off by default.
5. Review ranked results with maintainers/community and record decisions.
6. Document the process in docs/contributor/PRIORITIZATION.md.
NOT IN SCOPE: implementing features.
ACCEPTANCE:
- [ ] Backlog is ranked with rationale; popularity doesn't override core quality.
VERIFY: published ranked backlog
COMMIT: docs(roadmap): add prioritization rubric and ranked backlog
````

### Slice 160 — Community contribution onboarding

````text
EXECUTE SLICE 160 — Contributor onboarding   [Phase 14 | Needs: 147]
SETUP NOTE (POST-MVP): Documentation/process slice; no code unless stated. Standing rules (Part 3A) apply.
GOAL: A newcomer can pick a task and land a PR.
INSTRUCTIONS:
1. Curate "good first issue" and "help wanted" issues with clear scope, files, acceptance, and test guidance; maintain a minimum pool.
2. Create a MAINTAINERS/CODEOWNERS map assigning module owners and review roles; document review SLAs.
3. Add a "first PR" guide and automated welcome checks (format, tests, docs links) with helpful failure messages.
4. Provide mentorship/communication channels and moderation policy aligned with the Code of Conduct.
5. Run an onboarding trial: one new contributor completes a bounded task; record friction and fix docs/tooling.
6. Track contributor metrics lightly (time-to-first-review, PR cycle time) to find bottlenecks — no personal tracking.
NOT IN SCOPE: governance restructuring.
ACCEPTANCE:
- [ ] A newcomer can identify and complete a bounded task using the docs.
VERIFY: onboarding trial report
COMMIT: docs(community): improve contributor onboarding and ownership
````

### Slice 161 — Platform parity audit

````text
EXECUTE SLICE 161 — Parity matrix   [Phase 14 | Needs: 157]
SETUP NOTE (POST-MVP): Documentation/process slice; no code unless stated. Standing rules (Part 3A) apply.
GOAL: Document what differs across platforms and why.
INSTRUCTIONS:
1. Build a feature x platform matrix (Windows/macOS/Linux/Android): playback, HW decode APIs, subtitles, library, network, PiP, media keys, file access, packaging, accessibility.
2. Test each cell on real devices, recording status (full / partial / unsupported / intentionally different) with notes and issue links.
3. Classify gaps: bug, platform limitation, engine limitation, deliberate design; assign an owner and a realistic target for fixable gaps.
4. Publish the matrix in docs/user/PLATFORM_SUPPORT.md and keep it generated from a data file updated per release.
5. Feed results into the prioritization backlog (Slice 159).
6. Add parity checks to the release gate for any feature claimed as cross-platform.
NOT IN SCOPE: closing every gap.
ACCEPTANCE:
- [ ] Parity matrix exists with owners and a realistic roadmap.
VERIFY: matrix + linked issues
COMMIT: docs(release): add platform parity audit
````

### Slice 162 — Strategic roadmap review

````text
EXECUTE SLICE 162 — Evidence-based roadmap   [Phase 14 | Needs: 158, 159, 161]
SETUP NOTE (POST-MVP): Documentation/process slice; no code unless stated. Standing rules (Part 3A) apply.
GOAL: Decide what's next from data, not feature count.
INSTRUCTIONS:
1. Collect evidence: measured performance vs targets, crash/bug trends, compatibility reports, parity gaps, maintainability metrics (build time, test flakiness, dependency age), community needs.
2. Revisit ADRs and revisit-triggers (libmpv engine fit, Rust usage, plugin system, casting, Android engine path) and update statuses with evidence.
3. Re-evaluate performance targets (Section 1.4) against measurements; update them or the engineering plan; never adjust targets silently.
4. Publish a roadmap separating **Committed** (resourced, scheduled) from **Exploratory** (research/spike) work, with explicit non-goals for the next cycle.
5. Review whether any public claims (docs, README, store listings) exceed the evidence and correct them.
6. Schedule the next roadmap review and the dependency/security review cadence.
NOT IN SCOPE: adding features to increase the feature count.
ACCEPTANCE:
- [ ] Roadmap is evidence-based and clearly separates committed from exploratory work; claims audited.
VERIFY: roadmap PR with linked evidence
COMMIT: docs(roadmap): publish evidence-based roadmap review
````

---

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
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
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
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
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
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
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
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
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
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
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
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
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
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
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
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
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
SETUP NOTE (CATALOG): Tests use in-memory or temp-dir SQLite. Record the exact SQLite versions on Windows (MSYS2) and Linux CI by command output, keep them identical (pin; ADR), and verify FTS5 on both before relying on it. Nothing is stored when history is off. Standing rules (Part 3A) apply.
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
SETUP NOTE (PLATFORM): Per-OS adapters behind interfaces. Windows behavior is tested here; Linux is built in CI with fakes; macOS is untested or BLOCKED. Never mark an item MET from a different OS. Credential Manager (109) is testable on Windows; Secret Service/Keychain are untested. Standing rules (Part 3A) apply.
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
SETUP NOTE (NETWORK): All tests run against a local controlled server; no internet or third-party services in tests. Threat model, consent, and off-by-default come before enabling any network feature. No credentials in logs. Verify which protocols the Windows mpv and the Linux CI mpv were built with — they differ. Standing rules (Part 3A) apply.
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
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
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
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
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
SETUP NOTE (UI): QML lives in src/ui/qml (existing layout). qmllint must report 0 warnings exactly as CI runs it (-I build/<preset>/apps/desktop, .qmllint.ini, pragma ComponentBehavior: Bound where needed): run tools/scripts/lint.ps1 -QmlOnly before pushing. QML never references engine/mpv symbols (boundary check). After Slice 046 use theme tokens only (token lint). Headless UI tests use QT_QPA_PLATFORM=offscreen and also run on Linux CI; anything needing a real window/GL is labeled needs-hw;interactive-session-only and visibly excluded from CI. Standing rules (Part 3A) apply.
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
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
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
SETUP NOTE (ENGINE): Unit-test logic mock-first. Verify real behavior with PlaybackScenario headless scenarios (vo=null/ao=null; generated fixtures added to tools/fixtures/generate.py + manifest). Capability detection decides what the UI shows: unsupported = disabled, never faked. Check mpv 0.42 option/property/command names against the installed mpv, not memory. The Linux CI mpv has no Lua, so treat "option not found" per feature with capability flags. Standing rules (Part 3A) apply.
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
SETUP NOTE (POST-MVP): Documentation/process slice; no code unless stated. Standing rules (Part 3A) apply.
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

# Appendix A — Quick-reference: slice dependency spine

```text
Phase 0:  001 → 002/003/004 → 005 → 006 → 007 → 008 → 009 → 010 → 011 → 012
Phase 1:  013 → 014 → 015 → 016 → 017 → 018 → 019 → 020 → 021 → 022 → 023 → 024 → 025 → 026 → 027 → 028
Phase 2:  029 → 030 → 031 → 032 → 033 → 034 → 035 → 036 → 037 → 038 → 039 → 040 → 041 → 042 → 043 → 044 → 045
Phase 3:  046 → 047 → 048 → 049 → 050 → 051 → 052 → 053 → 054 → 055 → 056 → 057 → 058 → 059 → 060 → 061
Phase 4:  062 → 063 (GO/NO-GO) → 064 → 065 → 066 → 067 → 068 → 069 → 070 → 071 → 072
Phase 5:  073 → 074 | 075 → 076 | 077 → 078 | 079 → 080 | 081 → 082 → 083
Phase 6:  084 → 085 → 086 → 087 → 088 → 089 → 090 → 091 → 092 → 093 → 094 → 095
Phase 7:  096 … 108  (mostly independent; each needs 034/049 baseline)
Phase 8:  109 → 110 → 111 | 112 | 113 → 114 → 115 | 116 → 117
Phase 9:  118 → 119 → 120 → 121 → 122 → 123       (entry condition applies)
Phase 10: 124 → 125 → 126 → 127 → 128             (entry condition applies)
Phase 11: 129 → 130 → 131 → 132 | 133 → 134 → 135 → 136 → 137 → 138 → 139 → 140 → 141 → 142
Phase 12: 143 → 144 → 145 → 146 → 147 → 148 → 149
Phase 13: 150 → 151 → 152 → 153 → 154 → 155 → 156 → 157
Phase 14: 158 → 159 → 160 → 161 → 162
```

> **Early-pull candidates** (safe to move earlier if needed): 129 (threat model) before Phase 7; 133/134 (sanitizer/static CI) right after Phase 2; 136 (benchmark harness) right after Phase 3. Do **not** move Phase 9/10 earlier than their entry conditions.

Execution order with addendum:
001–054, 164, 055–057, 176, 058–073, 172, 074–081, 165, 082–083, 174, 084–091, 167, 092, 169, 093, 171, 094, 170, 095–096, 168, 097–098, 175, 099–100, 163, 101–102, 177, 103–107, 166, 108–112, 178, 113–131, 173, 132–162, 179.

# Appendix B — Changes from the original 120-slice blueprint

| Change | Detail |
|---|---|
| Slice count | 120 → **162** (+42) for tighter scope and control |
| Instruction format | Every slice has **4–8 numbered instructions**, plus Goal / Not-in-scope / Acceptance / Verify / Commit |
| Phases | 15 → 14 build phases with explicit **Phase Gates** and entry conditions (Phases 9, 10) |
| Split slices | Open/Windows/macOS/Linux packaging split from integration; HW decode split into diagnostics + fallback; subtitle styling moved next to playback features; static analysis split from sanitizers |
| New slices | Fixture generator (029), logger interface (014), mock engine + contract tests (020), threading model (023), composition root (026), event-loop and property layers (032, 034), headless harness (044), component primitives (047), queue UI (060), track menus (061), libmpv-on-Android go/no-go (063), Android rendering + intents (069, 072), OS media controls (082), power inhibition (083), schema/repositories (085), library portability (095), ReplayGain (105), stats overlay (107), credential store (109), TV mode (117), plugin broker + SDK (121, 123), Rust supply chain (128), input hardening (131), soak tests (141), supply-chain gate (142), a11y round 2 (149), update design (154) |
| Risk reordering | Android libmpv feasibility is a **go/no-go slice (063)** immediately after the Android build target; credential store (109) precedes any authenticated network feature; threat models precede network, plugin, and Rust work |
| Cleanup | Original markdown rendering errors (stray `\` line breaks, broken bullet lists in §4 and Part V, collapsed numbered lists) were rewritten as proper tables, lists, and fenced blocks |

> **Final reminder:** these 162 slices are a roadmap, not a promise that one agent can finish the application in one session. Start at Slice 001, keep every slice buildable, validate Android playback at Slice 063, and publish only measured claims.

# Appendix C — Patch notes (setup-specific changes)

This file was patched after Phase 2 to match the verified setup and the user's feature list.

1. Part 3A added: standing rules and verified environment facts (Windows MSYS2 vs Linux CI, 60-second timeouts, mock-first, pre-push checklist, no values from memory, MET/NOT MET/BLOCKED).
2. Slice 046 replaced: one source of truth for tokens, contrast checker wired to CTest and CI, token-usage lint with a planted-violation proof, accent and density as tokens, reduced-motion only if a supported API is verified.
3. SETUP NOTE lines injected into Slices 047–179 (UI, LOGIC, ANDROID, WINDOWS, MACOS, LINUX, PLATFORM, CATALOG, ENGINE, NETWORK, PLUGIN, RUST, SECURITY, PERF, RELEASE, POST-MVP). They carry environment facts so each slice stays self-contained and paste-ready.
4. Instruction appends (no new instruction numbers): 049 (custom speed, skip intervals, exact/fast seek), 057 (skip intervals, seek mode, cache limits, per-file toggles), 096 (live chapter-list parsing), 097 (bookmark notes), 099 (balance, night mode, limiter rule), 112 (RTSP native rules), 133 and 134 (audit existing CI before adding).
5. Addendum Slices 163–179 added in Part 6 with Insert-after positions, so no existing number changed.
6. Reasons: Windows and Linux dependencies differ (MSYS2 rolling vs pinned); Linux CI mpv has no Lua; MinGW cannot run sanitizers; the repo is private so the agent cannot read CI; real hardware (Android device, Mac, AV receiver, certificates) is absent and those items must stay BLOCKED until the user supplies evidence.
