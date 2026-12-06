# ADR-0011: Qt 6 Version Pin (MSYS2 UCRT64 Dev Environment)

- **Status**: `proposed` *(local dev uses rolling MSYS2 UCRT64; release pin pending)*
- **Date**: `2026-12-06`

## Context

`CMakeLists.txt` requires `Qt6 >= 6.5` (`Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`). Local Windows development uses MSYS2 UCRT64 so Qt 6 matches the `g++ 16.2.0-7` compiler and `libmpv` runtime ABI.

## Decision

Record the currently installed MSYS2 UCRT64 Qt 6 packages:
- `mingw-w64-ucrt-x86_64-qt6-base` `6.12.1-2`
- `mingw-w64-ucrt-x86_64-qt6-declarative` `6.12.1-1`
- `mingw-w64-ucrt-x86_64-qt6-shadertools` `6.12.1-1`
- `mingw-w64-ucrt-x86_64-qt6-svg` `6.12.1-1`

**Non-reproducibility notice**: MSYS2 is a rolling distribution (`msys2-package, not hash-pinned`); this local environment build is **not reproducible**. Release/CI builds must pin an explicit Qt 6 version and archive/installer hash before shipping.
