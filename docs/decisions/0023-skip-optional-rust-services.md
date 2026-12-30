# ADR-0023: Skip Optional Rust Services (Phase 10)

- **Status:** Accepted
- **Date:** 2026-12-30
- **Deciders:** Aurora Player Maintainers
- **Related Slices:** 124, 125, 126, 127, 128

## Context

Phase 10 (`Slices 124–128`) is gated by an explicit entry condition in `docs/AI_AGENT_SLICES.md`:

> **Entry condition:** a written justification (profiling data or a concrete memory-safety argument) must exist in an ADR before Slice 124 starts. If not justified, **skip Phase 10 entirely**.

Current evaluation:
1. No profiling evidence shows a bottleneck in C++20 `aurora_catalog` / `aurora_core` / `aurora_plugins` that requires moving a worker to Rust (Slice 126 also depends on Slice 136 benchmark data).
2. The Windows MSYS2 UCRT64 development environment and existing CI workflow do not install or pin `rustc`/`cargo` (`where.exe rustc cargo` returns not found).
3. All parser, validator, and plugin-sandbox boundaries in C++20 are already isolated, covered by ASan/UBSan/TSan presets, and pass without FFI boundary overhead.

## Decision

Skip Phase 10 (`Slices 124–128`) entirely and retain the single-language C++20 + Qt 6/QML architecture.

## Consequences

- No `src/rust-services/` Cargo workspace or `AURORA_ENABLE_RUST` CMake path is added.
- Phase 11 (`Slices 129–142`) proceeds directly on the C++20 codebase.
- If future Phase 11 benchmarks (Slice 136) identify a concrete hotspot or parser-safety boundary that justifies Rust, a superseding ADR may re-open Phase 10.
