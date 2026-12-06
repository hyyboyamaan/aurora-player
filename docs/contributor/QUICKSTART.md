# Aurora Player — Developer Quickstart

> **Status**: Early Alpha (developer preview, not for end users).

## Windows (MSYS2 UCRT64) — Tested End-to-End

Prerequisites:
- MSYS2 UCRT64 toolchain (`mingw-w64-ucrt-x86_64-gcc`, `mingw-w64-ucrt-x86_64-cmake`, `mingw-w64-ucrt-x86_64-ninja`, `mingw-w64-ucrt-x86_64-qt6-base`, `mingw-w64-ucrt-x86_64-qt6-declarative`, `mingw-w64-ucrt-x86_64-mpv`, `mingw-w64-ucrt-x86_64-ffmpeg`, `python`).

From a clean checkout in PowerShell:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
cmake --preset dev-debug
cmake --build --preset dev-debug
powershell -NoProfile -ExecutionPolicy Bypass -File tools/scripts/e2e-smoke.ps1
```

To launch the player manually with a local media file or use the **Open File** button:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
$env:QT_QPA_PLATFORM = "windows"
.\build\dev-debug\aurora_desktop.exe .\build\dev-debug\fixtures\chapters.mkv
```

Run the full local test suite (in an interactive Windows desktop session for OpenGL tests):

```powershell
ctest --preset dev-debug --output-on-failure
```

### Pre-Push Checklist (Windows)

Before pushing QML/C++/CI changes, run:

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
powershell -NoProfile -ExecutionPolicy Bypass -File tools/scripts/check_boundaries.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools/scripts/lint.ps1 -QmlOnly -BuildDir build/dev-debug
powershell -NoProfile -ExecutionPolicy Bypass -File tools/scripts/format-check.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File tools/scripts/e2e-smoke.ps1
ctest --preset dev-debug --output-on-failure
```

## Linux (Ubuntu 24.04)

> **Support note**: **CI-tested for build and headless tests only** (`QT_QPA_PLATFORM=offscreen`, `needs-hw` windowed/OpenGL tests excluded). Interactive desktop playback on Linux has not been verified locally.

```sh
cmake --preset ci-linux
cmake --build --preset ci-linux
ctest --preset ci-linux -LE needs-hw --output-on-failure
```

## macOS

> **Support note**: **untested**.
