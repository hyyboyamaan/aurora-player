# ADR-0002: C++20 Application and Domain Core

- **Status**: `accepted`
- **Date**: `2026-12-05`

## Context

The application and domain layers (`src/app/`, `src/domain/`) orchestrate playback state, playlists, persistence, and Qt view models while interfacing directly with C/C++ libraries (`libmpv`, Qt 6, SQLite).

## Decision

Implement the application and domain layers in **standard C++20**, keeping `src/domain/` free of Qt UI and `libmpv` dependencies so core logic can be compiled and tested headlessly.

## Alternatives Considered

1. **Rust Core (with C++/Qt FFI bridge)**:
   - *Pros*: Memory safety guarantees at compile time, Cargo ecosystem, strong concurrency ergonomics.
   - *Cons*: Requires maintaining an FFI boundary (`cxx` / `cbindgen`) between Rust, Qt 6 C++ QML bindings, and `libmpv` C callbacks for every state transition in the MVP hot path.
2. **Kotlin Multiplatform (KMP)**:
   - *Pros*: Good fit for Android/JVM targets and shared state logic.
   - *Cons*: Awkward C/C++ interop with Qt 6 and `libmpv` on desktop Linux/Windows/macOS; adds Kotlin/Native or JVM runtime overhead.

## Consequences / Tradeoffs

- **Positive**: Zero-overhead interop with Qt 6, `libmpv`, SQLite, and OS platform SDKs; single CMake build graph; fast headless unit testing of `src/domain/`.
- **Negative**: Manual memory/lifetime discipline required; requires strict compiler warnings (`-Wall -Wextra -Wpedantic -Werror` / `/W4 /WX`) and sanitizer runs in CI.

## Revisit Triggers

- Memory-safety defects (use-after-free, data races) in C++20 application/parsing code exceed **2 severity-1/2 bugs per release cycle** despite ASan/TSan CI gates.
- A non-Qt UI target (e.g., native Android Jetpack Compose) becomes primary and makes a language-neutral core more valuable than direct Qt C++ integration.
