# GENERAL.md — Master Agent Operating Protocol

This document is the central coordination protocol for `docs/agent/`. Every coding agent working on Aurora Player *(provisional codename)* must follow this protocol alongside `AGENTS.md`.

---

## 1. Core Operating Principle

- **The repository is the permanent memory.** Conversation history is temporary.
- Nothing important about project architecture, decisions, failures, slice progress, or next steps may exist exclusively in chat history.
- Any meaningful knowledge or state change must be persisted in the appropriate `docs/agent/` file before finishing a task or ending a session.

## 2. Mandatory Reading Order

Before beginning any development work, read in order:

1. `docs/agent/GENERAL.md`
2. `docs/agent/CONTEXT.md`
3. `docs/agent/NAVIGATION.md` (CINS architectural routing & index queries)
4. `docs/agent/FAILED.md`
5. `docs/agent/HANDOFF.md`
6. `docs/agent/states.json`
7. `AGENTS.md` and the target slice specification in `docs/AI_AGENT_SLICES.md`.

If an agent has already read these files in the current session, it may reread only those that changed, provided no updates were missed.

## 3. Source-of-Truth Hierarchy

1. **Actual source code, build configuration, and executable behavior** — authoritative for implementation facts.
2. **Verified test and CI output** — authoritative for validation claims.
3. **`docs/agent/states.json`** — authoritative for structured slice status, attempts, and progress stats.
4. **`docs/AI_AGENT_SLICES.md`** — authoritative for slice IDs, dependencies, scope, `NOT IN SCOPE`, and acceptance criteria *(note: `AGENTS.md` repository layout overrides blueprint paths)*.
5. **`docs/agent/CONTEXT.md`** — authoritative for architecture, requirements, and established decisions.
6. **`docs/agent/FAILED.md`** — authoritative for historical failures and prevention rules.
7. **`docs/agent/HANDOFF.md`** — authoritative for current operational state and immediate next action.
8. **Conversation history** — supplemental context only.

When sources conflict, do not silently pick whichever is convenient: investigate, record the discrepancy, update the affected memory files, and preserve historical context.

## 4. Before Every Slice

1. Read the complete slice specification in `docs/AI_AGENT_SLICES.md`.
2. Verify all `depends_on` slices are `done` in `docs/agent/states.json`.
3. Inspect relevant source files and existing tests using `docs/agent/NAVIGATION.md` and `python docs/agent/cins.py query|impact` before broad directory searches.
4. Search `docs/agent/FAILED.md` for related failures and prevention rules.
5. Check `docs/agent/CONTEXT.md` and `AGENTS.md` for architectural boundaries and constraints.
6. Confirm the slice is `pending` (or resumable) and check its `attempts` count (`< 3`).
7. When a genuine implementation attempt begins: set `"current_slice"` to the slice ID, set `"status": "in_progress"`, increment `"attempts"`, recalculate `"stats"`, and update `docs/agent/HANDOFF.md`.

Never start implementation while required prerequisites remain unresolved.

## 5. During Implementation

- Implement strictly the requested slice; honor `NOT IN SCOPE`.
- Avoid unrelated refactoring or speculative features.
- Preserve existing functionality and architectural boundaries (`src/playback/mpv/` isolation, `Theme.*` tokens only in QML, zero telemetry/ads/sensitive logging).
- Write or update deterministic tests (`MockEngine`/mock-first + real `MpvEngine` or `offscreen` QML tests as appropriate).
- Never suppress errors or weaken assertions merely to make tests pass.
- Never fabricate test results, timings, or commit hashes.
- Inspect the full `git diff` before accepting changes.

## 6. After Every Slice

1. Review all changed files and `git diff` for unintended edits.
2. Run slice-specific tests, full `ctest --preset dev-debug --output-on-failure`, and all required checks (`check_boundaries.ps1`, `lint.ps1 -QmlOnly`, `lint-qml-tokens.py`, `check-contrast.py`, `format-check.ps1`, `check-pins.py`, `verify-action-pins.py`, `actionlint` where applicable).
3. Verify every acceptance criterion with real evidence (or mark hardware/manual items `BLOCKED` / `(unverified)` explicitly).
4. Record any newly discovered failures or pitfalls in `docs/agent/FAILED.md`.
5. Update `docs/agent/CONTEXT.md` if architecture, dependencies, or key decisions changed.
6. Update `docs/agent/states.json` (`status: "done"` or `"blocked"`, `commit`, `notes`, `current_slice: null`, recalculated `stats`, validated JSON).
7. Run `python docs/agent/cins.py update && python docs/agent/cins.py verify` so `docs/agent/CODEBASE_INDEX.json` stays synchronized with tracked files.
8. Update `docs/agent/HANDOFF.md` with exact verification evidence and the next action.
9. Report the outcome with evidence.

## 7. Failure Handling & Attempt Cap

- **Maximum attempts per slice**: `3` (`max_attempts_per_slice: 3` in `states.json`).
- Do not increment `attempts` for passive inspection; increment only when a genuine implementation attempt starts, and never reset `attempts` across agent/session switches.
- On failure: collect logs/evidence, check `FAILED.md`, isolate root cause, record reusable discoveries in `FAILED.md`, apply targeted fixes, and re-verify.
- After `3` unsuccessful attempts (or an unresolvable blocker), set slice `status` to `"blocked"`, document the blocker in `states.json` and `HANDOFF.md`, and stop rather than retrying blindly.

## 8. Memory Synchronization Rules

| Event | Required Updates |
|---|---|
| New architectural decision | `CONTEXT.md` |
| New failure or debugging discovery | `FAILED.md` |
| Slice begins | `states.json`, `HANDOFF.md` |
| Slice completes | `states.json`, `HANDOFF.md` |
| Slice becomes blocked | `states.json`, `FAILED.md` (if applicable), `HANDOFF.md` |
| Project structure or dependency changes | `CONTEXT.md` |
| Session ends or agent switches | `HANDOFF.md` (and `states.json` if state changed) |

## 9. Git and Repository Safety

- Never discard unrelated user changes or overwrite uncommitted work.
- Never run destructive Git commands without explicit authorization.
- Never claim a commit or CI pass without verifying Git history / actual CI output.
- Never commit secrets, credentials, signing keys, or media sample files.
- Use Conventional Commits (`<type>(<scope>): <summary>`) matching the slice specification when committing.

## 10. Agent Handoff Protocol

When a new coding agent takes over:

1. Read `GENERAL.md`, `CONTEXT.md`, `FAILED.md`, `HANDOFF.md`, and `states.json`.
2. Verify `git branch --show-current`, `git status --short`, and `git log -n 5 --oneline`.
3. Reconcile documented state with the actual repository if any discrepancy exists.
4. Proceed with the documented Next Action (asking the operator only when a decision or authorization cannot be resolved from repository evidence).

## 11. Session Termination Protocol

Before ending any session:

- Update `HANDOFF.md` and synchronize `states.json`.
- Record meaningful failures in `FAILED.md` and architectural decisions in `CONTEXT.md`.
- Document uncommitted changes and the exact next action.
- Verify all five files in `docs/agent/` remain mutually consistent and `states.json` validates.

## 12. Reporting Format

After completing a task, report concisely:

- **Task:** `[Task/slice ID]`
- **Status:** `MET` / `NOT MET` / `BLOCKED`
- **Implementation:** `[Summary of changes]`
- **Files modified:** `[List]`
- **Verification:** `[Exact commands and observed results]`
- **Acceptance criteria:** `[Verified / Not verified]`
- **Failures recorded:** `[F-XXX IDs or None]`
- **Git:** `[Commit hash or uncommitted changes]`
- **Memory updated:** `[Updated docs/agent/ files]`
- **Next action:** `[Exact next step]`
