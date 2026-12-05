# Building on Windows — Aurora Player *(Provisional Codename)*

## 1. Prerequisites

- Visual Studio 2022 (MSVC 19.34+) or MSYS2 UCRT64 (`g++` C++20)
- CMake >= 3.24, Ninja >= 1.11, Python 3.11+
- Pinned `libmpv` (`0.39.0`) development package (headers `mpv/client.h`, import library `libmpv.dll.a` or `mpv.lib`, and runtime `libmpv-2.dll`)

## 2. Configuring `libmpv`

1. Verify the downloaded archive hash with `python tools/scripts/verify-mpv-hash.py --archive <path> --platform windows-x64`.
2. Extract to a local SDK folder (e.g., `C:\deps\mpv-0.39.0`) and pass `-DAURORA_MPV_ROOT=C:/deps/mpv-0.39.0 -DAURORA_BUILD_MPV=ON` to CMake.
3. Ensure `libmpv-2.dll` is on `PATH` or copied alongside `mpv_link_test.exe` / `aurora_desktop.exe` at runtime.

## 3. Build & Link Test

```powershell
cmake --preset dev-debug -DAURORA_BUILD_MPV=ON -DAURORA_MPV_ROOT=C:/deps/mpv-0.39.0
cmake --build --preset dev-debug --target mpv_link_test
.\build\dev-debug\src\playback\mpv\mpv_link_test.exe
```
