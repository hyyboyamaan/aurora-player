# Contributing to Aurora Player *(Provisional Codename)*

Thank you for your interest in contributing. Before opening a pull request, please review [`AGENTS.md`](AGENTS.md), [`docs/architecture/OVERVIEW.md`](docs/architecture/OVERVIEW.md), [`docs/IDENTITY.md`](docs/IDENTITY.md), [`CODE_OF_CONDUCT.md`](CODE_OF_CONDUCT.md), and [`SECURITY.md`](SECURITY.md).

## 1. Setup & Architecture Pointers

- **Project Overview & Boundary Check**: See [`README.md`](README.md) and run `tools/scripts/check_boundaries.ps1` after any source/header edit.
- **Architectural Rules**: UI (`src/ui/`) and domain (`src/domain/`, `src/app/`) must **never** include `libmpv` headers or call `mpv_*` APIs (`src/playback/mpv/` only).
- **Privacy & Offline Invariants**: No ads, no telemetry, no logging of raw user paths/URLs/credentials, and no committed media samples or signing keys.

## 2. Slice & Issue Workflow

- Work is organized into small, numbered slices. Open or reference an issue before starting non-trivial work.
- **Branch naming**: `<type>/slice-<NNN>-<short-slug>` (e.g., `feat/slice-021-playback-engine`).
- **PR size**: Keep PRs focused on **one slice or one self-contained fix**. Avoid unrelated refactors or cleanup.

## 3. Conventional Commits

Format: `<type>(<scope>): <summary>`

- **Types**: `feat`, `fix`, `docs`, `chore`, `refactor`, `test`, `build`, `ci`, `perf`
- **Scopes**: `charter`, `repo`, `build`, `ci`, `domain`, `playback`, `mpv`, `ui`, `android`, `windows`, `macos`, `linux`, `catalog`, `security`, `release`

Examples:
- `docs(charter): add product charter`
- `feat(playback): define PlaybackEngine seek contract`
- `fix(mpv): handle null track metadata cleanly`
- `test(domain): cover queue wrap-around invariants`

## 4. Testing & Review Checklist

- Add or update unit/integration tests in `tests/` alongside code changes (fixtures in `tests/fixtures/` must be manifests/generators only).
- Verify before requesting review:
  - [ ] Scope matches the target slice / issue (`NOT IN SCOPE` respected).
  - [ ] `tools/scripts/check_boundaries.ps1` passes.
  - [ ] Build and targeted tests pass with no new compiler warnings.
  - [ ] No raw user paths, URLs, credentials, secrets, or media files added.
  - [ ] Third-party dependencies/assets recorded in [`docs/LICENSING.md`](docs/LICENSING.md) / [`docs/ASSETS.md`](docs/ASSETS.md).

## 5. DCO / CLA Policy

- **Status**: **PENDING** (Developer Certificate of Origin vs. Contributor License Agreement to be decided alongside the project license in [`docs/LICENSING.md`](docs/LICENSING.md) before Slice 021).
