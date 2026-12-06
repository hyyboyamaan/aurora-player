# ADR-0008: libmpv Desktop Acquisition Strategy

- **Status**: `accepted` *(desktop)* · *Android deferred to Slice 063*
- **Date**: `2026-12-05`

## Context

Aurora Player *(provisional codename)* requires a reproducible, pinned `libmpv` (`>= 0.39.0`, client API `2.x`) across Windows, macOS, and Linux without pulling moving branches (`main`/`master`) or leaking `<mpv/client.h>` outside `src/playback/mpv/`.

## Decision

1. **Linux**: Use `pkg-config` (`libmpv-dev` from the pinned CI/distro image) for developer and CI builds, and a pinned LGPL source build (`meson setup -Dgpl=false`) for portable release artifacts (Flatpak/AppImage).
2. **Windows & macOS**: Current local Windows UCRT64 development uses the rolling MSYS2 package `mingw-w64-ucrt-x86_64-mpv` (`0.42.0-2`, client API `2.6`, `msys2-package, not hash-pinned` in `cmake/mpv-pins.json`). **This MSYS2 rolling build is not reproducible**; release builds will switch to a SHA-256-verified prebuilt archive or source build.
3. **CMake Isolation**: Wrap discovery in `cmake/FindAuroraMpv.cmake` producing `Aurora::mpv`, linked **PRIVATE**ly only by targets inside `src/playback/mpv/`.

## Alternatives Considered

1. **Compile FFmpeg + mpv + libass from source on every CI run**:
   - *Pros*: Total control over `-Dgpl=false` flags on every platform.
   - *Cons*: Adds 20–40+ minutes per clean CI run across 3 OSes unless a custom binary cache is maintained.
2. **Unpinned nightly/master prebuilts**:
   - *Pros*: Always latest bugfixes.
   - *Cons*: Non-reproducible builds, breaks `tools/scripts/check-pins.py`, and risks silent ABI/license drift.

## Consequences / Tradeoffs

- **Positive**: Fast local/CI setup, strict `Aurora::mpv` target isolation, and verifiable SHA-256 pins before extraction.
- **Negative**: Prebuilt desktop archives may be GPL-configured unless explicitly built with `-Dgpl=false`; this is flagged in `docs/LICENSING.md` for the pending license decision.

## Revisit Triggers

- Prebuilt Windows/macOS `libmpv` archives are unavailable in an LGPL-compatible build when the application license is finalized (before Slice 021/release).

## Linux CI Note

- **Linux CI (`ubuntu-24.04`)**: Ubuntu 24.04's `libmpv-dev` (`0.37.0`) and `libplacebo-dev` (`6.338.x`) are older than the pinned `mpv v0.42.0` (`>=7.387.0` `libplacebo` floor in `meson.build`). Linux CI builds `libplacebo` (`v7.387.0`) and `libmpv` (`v0.42.0`) into a cached prefix via `tools/scripts/build-linux-deps.sh` and resolves them through `PKG_CONFIG_PATH`.
