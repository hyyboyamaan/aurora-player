# ADR-0005: Optional Isolated Rust Services (Not in MVP Hot Path)

- **Status**: `proposed`
- **Date**: `2026-12-05`

## Context

Future post-MVP features (such as untrusted playlist/metadata parsing, background library indexing, or sandboxed network/plugin helpers) may process untrusted external inputs where memory safety and process isolation are especially valuable. However, introducing Rust into the MVP build or playback hot path adds toolchain, FFI, and packaging complexity.

## Decision

**Rust is NOT in the MVP hot path.** The MVP builds and runs purely with C++20, Qt 6, `libmpv`, and SQLite. Rust may be introduced **only** in isolated helper services/processes and **only** when a future slice explicitly calls for it.

## Alternatives Considered

1. **Pure C++20 In-Process Parsers Only**:
   - *Pros*: Single language, single CMake toolchain, zero FFI/IPC serialization overhead.
   - *Cons*: Parsing untrusted external media metadata or network feeds in-process increases memory-corruption blast radius unless sandboxed in a separate process.
2. **Separate Out-of-Process C++20 Helper**:
   - *Pros*: Reuses the existing C++20 toolchain while achieving process isolation.
   - *Cons*: Still lacks compile-time memory safety guarantees for complex untrusted input parsers compared to Rust.

## Consequences / Tradeoffs

- **Positive**: Keeps MVP build, CI, and cross-compilation simple; reserves Rust for high-value isolation boundaries without slowing down core playback delivery.
- **Negative**: When an isolated Rust service is eventually added, CI and packaging pipelines will need Cargo cross-compilation and IPC contract tests.

## Revisit Triggers

- A future slice introduces an untrusted-input parser or network-facing component whose security review requires memory-safe process isolation, **or** Cargo toolchain overhead blocks target platform packaging (e.g., Android/Flathub) by **> 20% CI build time**.
