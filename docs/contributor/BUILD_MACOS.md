# Building on macOS — Aurora Player *(Provisional Codename)*

## 1. Prerequisites

- Xcode 15+ (AppleClang C++20), CMake >= 3.24, Ninja >= 1.11
- Pinned `libmpv` (`0.39.0`, e.g., `brew install mpv` or pinned `.dylib` bundle)

## 2. dylib & `@rpath` Setup

1. Pass `-DAURORA_BUILD_MPV=ON -DAURORA_MPV_ROOT=$(brew --prefix mpv)` (or your pinned SDK path).
2. For `.app` bundle distribution, embed `libmpv.2.dylib` under `Contents/Frameworks/` and set `CMAKE_INSTALL_RPATH "@executable_path/../Frameworks"` so `dyld` resolves `@rpath/libmpv.2.dylib` without system Homebrew paths.

## 3. Build & Link Test

```sh
cmake --preset dev-debug -DAURORA_BUILD_MPV=ON
cmake --build --preset dev-debug --target mpv_link_test
./build/dev-debug/src/playback/mpv/mpv_link_test
```
