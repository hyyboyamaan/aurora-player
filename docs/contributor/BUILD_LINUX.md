# Building on Linux — Aurora Player *(Provisional Codename)*

## 1. Prerequisites

- GCC 12+ or Clang 15+, CMake >= 3.24, Ninja >= 1.11, `pkg-config`
- `libmpv` development headers (`libmpv-dev` on Debian/Ubuntu, `mpv-libs-devel` on Fedora, `mpv` on Arch)

## 2. pkg-config Discovery

`cmake/FindAuroraMpv.cmake` queries `pkg-config mpv` automatically when `AURORA_MPV_ROOT` is not set.

## 3. Build & Link Test

```sh
cmake --preset dev-debug -DAURORA_BUILD_MPV=ON
cmake --build --preset dev-debug --target mpv_link_test
./build/dev-debug/src/playback/mpv/mpv_link_test
```
