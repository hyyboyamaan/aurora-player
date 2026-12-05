# ADR-0001: Qt 6 / Qt Quick (QML) for UI

- **Status**: `accepted` *(desktop MVP; mobile/Android UI ergonomics to be validated in Slice 077)*
- **Date**: `2026-12-05`

## Context

Aurora Player *(provisional codename)* requires a hardware-accelerated, cross-platform UI capable of rendering video surfaces smoothly alongside responsive OSD controls, playlists, and native-feeling desktop integration without bundling a browser engine.

## Decision

Use **Qt 6 / Qt Quick (QML)** in `src/ui/` for the presentation layer, communicating with the C++20 application layer (`src/app/`) via Qt meta-object / view-model bindings.

## Alternatives Considered

1. **Flutter**:
   - *Pros*: Strong mobile/desktop rendering, fast hot reload, single Dart UI codebase.
   - *Cons*: Embedding a native `libmpv` OpenGL/Vulkan texture cleanly on Windows/macOS/Linux requires platform-specific texture plugins and a Dart/C++ FFI bridge, increasing surface area and binary/runtime complexity.
2. **Compose Multiplatform**:
   - *Pros*: Modern declarative Kotlin UI, strong Android alignment.
   - *Cons*: Desktop video-surface interop (`libmpv` texture sharing) and JVM/Skia footprint on desktop add FFI/interop overhead; less mature C++20 desktop integration.
3. **Native UI per Platform (WinUI 3 / AppKit-SwiftUI / GTK4 / Jetpack Compose)**:
   - *Pros*: Maximum native OS fidelity on each platform.
   - *Cons*: Four separate UI codebases for a small team; multiplies feature delivery and bug-triage cost by 4x.
4. **Electron / Tauri**:
   - *Pros*: Web-tech ecosystem and rapid styling.
   - *Cons*: Electron ships Chromium + Node (high RAM/cold-launch overhead); Tauri's system WebView varies across OSes and lacks a direct zero-copy `libmpv` GPU render surface inside the web canvas.

## Consequences / Tradeoffs

- **Positive**: Direct C++20 integration, mature OpenGL/RHI video surface embedding (`QQuickFramebufferObject` / `QSGRenderNode` / `QQuickRhiItem`), low idle memory, and single UI codebase for desktop targets.
- **Negative**: Requires managing Qt 6 LGPLv3/GPLv3 licensing obligations (see `docs/LICENSING.md`), QML learning curve, and platform-specific touch adaptation if Android ships later.

## Revisit Triggers

- Cold-launch time exceeds **1.5 s** on baseline desktop hardware due to Qt/QML initialization after Slice 062 optimization.
- `libmpv` GPU surface embedding on Wayland, macOS Metal/ANGLE, or Android causes unresolvable frame-pacing or tearing regressions during platform validation (Slices 062/073/075/077).
