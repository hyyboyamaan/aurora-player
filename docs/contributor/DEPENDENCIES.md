# Dependency Pinning & Toolchain Policy

All third-party dependencies for **Aurora Player** *(provisional codename)* must be reproducible, audited, and strictly pinned before entering the build graph.

## 1. Pinning Rules

1. **Exact Version + Cryptographic Hash**:
   - **vcpkg (`vcpkg.json`)**: Must specify an exact `builtin-baseline` 40-character Git commit SHA and exact `overrides` versions where needed.
   - **CMake `FetchContent` / Tarballs**: Must pin an immutable Git commit SHA or release tag **plus** `URL_HASH SHA256=<hex>` for archive downloads.
   - **Cargo (`Cargo.toml` / `Cargo.lock`)** *(isolated services only, when authorized)*: Exact `=X.Y.Z` or committed `Cargo.lock` required.
   - **GitHub Actions (`.github/workflows/*.yml`)**: All third-party `uses:` references must be pinned to an immutable 40-character Git commit SHA (with an optional version comment, e.g. `# v4.2.2`). Mutable tags like `@v4` or `@main` are forbidden.
2. **Forbidden Specifiers**:
   - Floating branches (`main`, `master`, `develop`, `head`, `HEAD`), `latest`, `*`, or open version ranges (`>=`, `^`, `~`) are **strictly forbidden** in dependency manifests.
   - Enforced automatically by [`tools/scripts/check-pins.py`](../../tools/scripts/check-pins.py) (also registered as CTest `policy.check_pins`).
3. **License & ADR Gate**:
   - Every dependency must be recorded in the audit table in [`docs/LICENSING.md`](../LICENSING.md) (component, version, SPDX license, link mode, source-offer status).
   - Any dependency that alters architectural boundaries requires an ADR in [`docs/decisions/`](../decisions/README.md).

## 2. Dependency Upgrade Procedure

1. Open a dedicated slice/PR for the dependency bump (do not mix feature work with dependency upgrades).
2. Verify upstream release notes, security advisories, and license/SPDX changes.
3. Update the pinned version, commit SHA / `builtin-baseline` / `SHA256` hash, and [`docs/LICENSING.md`](../LICENSING.md).
4. Run `python tools/scripts/check-pins.py`, `scripts/check_boundaries.ps1`, and full build + CTest suite.

## 3. Toolchain Version Matrix

| Tool | Target / Minimum Version | Status | Notes |
|---|---|---|---|
| **CMake** | `>= 3.24` (presets v6) | `unverified` | Not yet installed on bootstrap host |
| **Ninja** | `>= 1.11` | `unverified` | Default generator in `CMakePresets.json` |
| **GCC (MSYS2 UCRT64)** | `g++` (C++20) | `tested` | Verified warning-clean compile of `aurora_core` + `aurora_player` |
| **Clang** | `>= 15` | `unverified` | Linux/macOS CI target |
| **MSVC** | Visual Studio 2022 (`19.34+`) | `unverified` | Windows CI target |
| **Python** | `3.14.7` (MSYS2 UCRT64) | `tested` | Used for `tools/scripts/check-pins.py` |
| **Qt 6** | `6.12.1` (`aqtinstall==3.3.0`) | `tested` | Windows MSYS2 UCRT64 `6.12.1-2`; Linux CI `ubuntu-24.04` via `aqtinstall==3.3.0` (`linux_gcc_64`) |
| **libmpv** | `0.42.0` (`v0.42.0`) | `tested` | Windows MSYS2 UCRT64 `0.42.0-2` (API `2.6`); Linux CI built from tag `v0.42.0` (`b0841e8c4d156b8403dc1876c4cbd9011eb583f3`) |
| **libplacebo** | `7.387.0` (`v7.387.0`) | `ci-pinned` | Satisfies `mpv v0.42.0` `meson.build` floor (`>=7.387.0`); Linux CI built from tag `v7.387.0` (`275f7dea27924cdd34ab2e6c20e448b6bc4fab65`) |
| **Android NDK** | `r26+` *(target)* | `unverified` | Stubbed for Slice 077 |
| **Xcode** | `15+` *(target)* | `unverified` | macOS CI target (Slice 073) |
| **clang-format** | `23.1.6` (`clang-format-23`) | `tested` | Local MSYS2 UCRT64 (`23.1.6-3`); CI `ubuntu-24.04` via `apt.llvm.org/noble` (`1:23.1.6~++20261116013850+5b10d2d74929-1~exp1~20261116133903.98`) |
