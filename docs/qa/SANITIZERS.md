# Sanitizer Builds, Suppressions, and CI Policy (Slice 133)

## 1. Presets & CI Jobs

| Preset | Sanitizers | CI Workflow | Notes |
|---|---|---|---|
| `asan` | AddressSanitizer + UndefinedBehaviorSanitizer + LeakSanitizer (`ASAN_OPTIONS=detect_leaks=1:abort_on_error=1`) | `.github/workflows/ci.yml` (`asan`) | Runs all non-`needs-hw` CTests with XML + symbolized log artifacts |
| `tsan` | ThreadSanitizer (`TSAN_OPTIONS=halt_on_error=1:print_suppressions=1`) | `.github/workflows/ci.yml` (`tsan`) | Runs with `tools/sanitizers/tsan.supp` |
| `fuzz` | Clang libFuzzer + ASan + UBSan | `.github/workflows/nightly-sanitizers.yml` | Extended nightly sanitizer & fuzz smoke |

## 2. Suppression Policy

- Suppressions live only in `tools/sanitizers/lsan.supp` and `tools/sanitizers/tsan.supp`.
- Every suppression entry MUST include:
  1. Target third-party stack frame (never blanket-suppress first-party code)
  2. Owner role
  3. Tracking issue / upstream reference and expiry review date.

## 3. Unsupported Runner Cases & Mitigations

- **Headless Linux CI**: `needs-hw` tests (`ui.render_smoke`, `ui.render_stress`, `ui.e2e_smoke`, `ui.window_geometry`) are excluded via `-LE needs-hw` and logged explicitly in CI output.
- **Qt Event Loop under TSan**: Known third-party internal thread-pool/QtDBus benign races are narrowly scoped in `tools/sanitizers/tsan.supp`.
- **Windows MSYS2 MinGW**: Does not ship libFuzzer/ASan runtime cleanly; Linux CI (`asan`, `tsan`, `nightly-sanitizers`) is the authoritative sanitizer gate.
