# Static Analysis & Warnings Policy (Slice 134)

## 1. Compiler Warnings Policy

- First-party targets enforce strict warning flags (`aurora_set_compiler_warnings`) and `AURORA_WARNINGS_AS_ERRORS=ON` in CI presets (`ci-linux`, `asan`, `tsan`).
- Third-party headers (`libmpv`, `Qt`, `SQLite`, `Catch2`) are included via `SYSTEM` include directories so upstream warnings do not pollute first-party diagnostics.

## 2. Active Analyzers & Policy Checks

| Check | Tool / Script | Scope |
|---|---|---|
| C++ Static Analysis | `tools/scripts/lint.sh` (`clang-tidy`) | First-party C++20 sources |
| QML Lint | `qmllint` (`tools/scripts/lint.ps1 -QmlOnly`) | All `src/ui/qml/*.qml` (0 warnings required) |
| Boundary Guard | `tools/scripts/check_boundaries.{py,ps1}` | Zero `mpv/*.h` / `mpv_*` outside `src/playback/mpv/` |
| Banned-Pattern Guard | `tools/scripts/banned-patterns.sh` | Zero `system()`, `popen()`, `dlopen()`, `LoadLibrary()` |
| Secret & SPDX Hygiene | `tools/scripts/check-secrets-spdx.py` | Private keys / token patterns |
| Dependency & Action Pins | `check-pins.py`, `verify-action-pins.py` | All deps & GitHub Actions pinned by version/SHA |
| Design Tokens & Contrast | `check-contrast.py`, `lint-qml-tokens.py` | WCAG contrast & `Theme.*` token usage |

## 3. Running Locally in One Command

```bash
bash tools/scripts/check-all.sh build/dev-debug
```
