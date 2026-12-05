# ADR-0007: Dependency Management via vcpkg Manifest Mode (Plus Pinned Tarballs Where Needed)

- **Status**: `accepted` *(desktop)* · `proposed` *(Android `libmpv` packaging to be validated in Slice 077)*
- **Date**: `2026-12-05`

## Context

Aurora Player *(provisional codename)* will depend on native C/C++ libraries (`Catch2`, `SQLite`, `libmpv`, and `Qt 6`) across Windows, macOS, Linux, and Android. Builds must be reproducible across developer machines and CI runners without floating versions or unverified binaries.

## Decision

Use **vcpkg in manifest mode** (`vcpkg.json` with a pinned `builtin-baseline` commit SHA and `vcpkg-configuration.json`) as the primary C++ dependency manager, supplemented by **SHA-256-pinned prebuilt or source tarballs** only where vcpkg cannot express required build flags or mobile ABIs cleanly (notably custom `--enable-lgpl` `libmpv`/FFmpeg builds and Android NDK `.so` artifacts).

## Alternatives Considered

1. **Conan 2**:
   - *Pros*: Flexible Python recipes, strong binary-cache support, good control over custom FFmpeg/mpv options.
   - *Cons*: Requires maintaining custom Conan recipes/profiles alongside CMake presets and introduces Python/Conan runtime state into every developer setup.
2. **Pinned Prebuilt Tarballs Only (CMake `FetchContent` / `ExternalProject`)**:
   - *Pros*: Zero external package-manager tool; self-contained in CMake.
   - *Cons*: Forces the project to build and host cross-platform binary archives for every dependency and OS/architecture matrix.

## Consequences / Tradeoffs

- **Positive**: Native CMake toolchain integration, deterministic `builtin-baseline` pinning, and straightforward Windows/macOS/Linux CI caching.
- **Negative**: `libmpv` LGPL build flags and Android NDK cross-compilation may still require an isolated SHA-256-pinned build script or prebuilt artifact alongside vcpkg.

## Revisit Triggers

- vcpkg `libmpv`/FFmpeg ports fail to support required LGPL build flags or fail Android NDK cross-compilation during Slice 021 or Slice 077.
- Clean CI dependency restore time exceeds **10 minutes** despite binary caching.
