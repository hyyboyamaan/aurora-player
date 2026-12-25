# AGENTS.md — Aurora Player *(Provisional Codename)* Standing Agent Instructions

## 1. Non-Negotiable Architecture

```
Qt 6 / Qt Quick (QML) UI (src/ui/{bridge,qml}/, apps/desktop/)
  -> C++20 Application & Domain Layer (src/app/{composition,concurrency,playback,qt,storage}/, src/domain/*)
    -> PlaybackEngine Interface (src/playback/interface/)
      -> libmpv Adapter (src/playback/mpv/)
        -> Platform Adapters (src/platform/)
        -> SQLite Persistence (src/persistence/)
```

- **UI**: Qt 6 / Qt Quick (QML) in `src/ui/{bridge,qml}/` and desktop entry point in `apps/desktop/` (tokens/assets in `ui/`).
- **Application & Domain**: Standard C++20 in `src/app/{composition,concurrency,include,playback,qt,storage}/` and `src/domain/{errors,include,logging,media,playback,playlist,queue,settings}/`.
- **Playback Abstraction**: Pure C++20 `PlaybackEngine` interface in `src/playback/interface/`.
- **libmpv Isolation**: **ONLY** `src/playback/mpv/` may `#include <mpv/...>` or call `mpv_*` APIs.
- **Tooling & Fixtures**: Generator/verification scripts in `tools/scripts/` and `tools/fixtures/`.
- **Authoritative Layout**: The real repository tree above is authoritative over blueprint paths in [`docs/AI_AGENT_SLICES.md`](docs/AI_AGENT_SLICES.md); all new slice files go into the existing directories.
- **Slice Numbers**: [`docs/AI_AGENT_SLICES.md`](docs/AI_AGENT_SLICES.md) (162-slice blueprint) is the only source of slice numbers.
- **Rust**: Only in isolated services and only when a slice explicitly calls for it (not in the MVP hot path).
- **Persistence**: Local SQLite in `src/persistence/`.
- **Offline & Privacy**: Ad-free, telemetry-free by default, open source, and fully functional offline for local playback.

## 2. Slice Discipline

1. **One slice per task**: Implement only the requested slice and strictly honor its `NOT IN SCOPE` list.
2. **Stop on missing prerequisites**: During `PREFLIGHT`, read `AGENTS.md`, `docs/architecture/OVERVIEW.md`, relevant ADRs in `docs/decisions/`, `git status`, and target code. If a prerequisite slice is missing or broken, **STOP** and report the blocker — never improvise around it.
3. **No unrequested changes**: No unrelated cleanup, renames, or speculative refactors.
4. **Protocol**: `PREFLIGHT` → `PLAN` → `IMPLEMENT` → `TEST` → `EVIDENCE` → `DIFF REVIEW` → `COMPLETION` → `HANDOFF`.
5. **No invented APIs**: Verify all library APIs against upstream headers/docs and pinned versions.

## 3. Verification Rules

- Always list the **exact commands** run and their **real pass/fail output**.
- **Never** claim a test, linter, or build passed unless you ran it after your final edit.
- If a check cannot run (e.g., missing tool), state **exactly what could not run and why**.
- Run `tools/scripts/check_boundaries.ps1` whenever source or header files change.

## 4. Dependency Rules

- Every new external dependency must be **justified**, **version-pinned**, and recorded in the audit table in [`docs/LICENSING.md`](docs/LICENSING.md).
- Any dependency or stack choice that alters architecture or boundaries requires an ADR in [`docs/decisions/`](docs/decisions/README.md).

## 5. Forbidden (NEVER)

- **NEVER** add telemetry, analytics, ads, or network phone-home behavior.
- **NEVER** log raw user file paths, URLs, or credentials.
- **NEVER** commit signing keys, credentials, or media sample files.
- **NEVER** execute shell commands built from user input.
- **NEVER** include `mpv/*.h` or call `mpv_*` APIs from `src/ui/`, `src/app/`, `src/domain/`, `src/platform/`, `src/persistence/`, or `src/playback/interface/`.

## 6. Repository Conventions

- **Commits**: Conventional Commits (`<type>(<scope>): <summary>`). Commit only when the slice says so, using its exact commit message.
- **Branches**: `<type>/slice-<NNN>-<short-slug>` (e.g., `feat/slice-021-playback-engine`).
- **Locations**:
  - Tests: `tests/` (fixtures in `tests/fixtures/` as manifests/generators only).
  - Documentation: `docs/` (`docs/PRODUCT_CHARTER.md`, `docs/IDENTITY.md`, `docs/LICENSING.md`, `docs/architecture/OVERVIEW.md`).
  - ADRs: `docs/decisions/` (use `docs/decisions/0000-template.md`).
- **Handoff Notes**: Record slice handoff status, blockers, and next-slice notes in `docs/contributor/HANDOFF.md` (once introduced) and in the slice completion summary.

## 7. Codebase Intelligence & Navigation System (CINS)

All CINS files reside in `docs/agent/`:
- **Start here**: Read `docs/agent/NAVIGATION.md` before broad directory exploration.
- **Query & Impact**: Use `python docs/agent/cins.py query <term>` to locate files/symbols and `python docs/agent/cins.py impact <path>` before editing headers/interfaces.
- **Maintain**: Run `python docs/agent/cins.py update` and `python docs/agent/cins.py verify` after adding, renaming, deleting, or structurally changing tracked files.
