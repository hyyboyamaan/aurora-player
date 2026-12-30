# First Pull Request & Contributor Onboarding (Slice 160)

## 1. Pick a Task

1. Filter issues labeled `good first issue` or `help wanted` (each includes target files, acceptance criteria, and test command).
2. Run `python tools/scripts/doctor.py` to verify your local toolchain.
3. Build and run tests:
   ```powershell
   cmake --preset dev-debug
   cmake --build build/dev-debug
   ctest --preset dev-debug --output-on-failure
   ```

## 2. Pre-PR Welcome Checks

Before opening a PR, run:
- `bash tools/scripts/check-all.sh build/dev-debug`
- `python tools/scripts/check-docs.py`

## 3. Review SLAs & Conduct

- **First Review SLA:** `48 hours` on business days for `good first issue` PRs.
- **Moderation & Conduct:** All contributors follow respectful, constructive review standards; maintainers moderate issue/PR threads per `.github/CODEOWNERS`.
