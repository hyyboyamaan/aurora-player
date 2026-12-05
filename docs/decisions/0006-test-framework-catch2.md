# ADR-0006: Catch2 v3 as C++20 Unit Test Framework

- **Status**: `accepted`
- **Date**: `2026-12-05`

## Context

Aurora Player *(provisional codename)* needs a C++20 unit-testing framework for `aurora_core` (`src/domain/`, `src/app/`, `src/playback/` interfaces) that integrates cleanly with CMake and CTest without pulling Qt GUI/Core dependencies into pure domain tests.

## Decision

Use **Catch2 v3** (`v3.7.1`, `Catch2::Catch2WithMain`) as the primary C++20 unit-testing framework, discovered via `find_package(Catch2 3 CONFIG QUIET)` with a pinned `FetchContent` fallback (`v3.7.1`). Qt Test (`QTest`) may still be used selectively in later slices specifically for Qt Quick / QML UI signal tests.

## Alternatives Considered

1. **GoogleTest (`gtest`)**:
   - *Pros*: Industry-standard, strong mocking (`gmock`), wide CI support.
   - *Cons*: Slightly heavier CMake integration and boilerplate (`TEST_F` macros); Catch2's `TEST_CASE` / `SECTION` / `REQUIRE` ergonomics are cleaner for domain state-machine tests.
2. **Qt Test (`QTest`)**:
   - *Pros*: Built into Qt 6, native `QSignalSpy` support for Qt/QML components.
   - *Cons*: Couples pure C++20 domain tests (`src/domain/`) to Qt Core and `QCoreApplication`, violating headless Qt-free domain testing goals.

## Consequences / Tradeoffs

- **Positive**: Pure C++20 header/static test target (`aurora_core_tests`), `BSL-1.0` permissive license, fast CTest discovery, zero Qt coupling in domain tests.
- **Negative**: Requires either a pre-installed `Catch2` package or initial network fetch when configuring with `AURORA_BUILD_TESTS=ON` for the first time.

## Revisit Triggers

- Catch2 v3 significantly increases clean CI build times (> **30 s** overhead on baseline runners) or causes toolchain incompatibilities on Android/MSVC targets.
