# ADR-0015: macOS Architecture Packaging Policy

- **Status**: Accepted
- **Date**: 2026-12-25
- **Related Slices**: 075

## Context

macOS supports Apple Silicon (`arm64`) and Intel (`x86_64`). Bundling both Qt 6 and `libmpv` + `FFmpeg` in a fat universal binary roughly doubles `.app` size (~140+ MB vs ~70 MB).

## Decision

Build **per-architecture bundles** (`arm64` primary on `macos-14` runners, optional `x86_64` slice) in CI, with an optional `lipo` universal merge only for release distribution if requested.

## Consequences

- Faster CI builds, smaller downloads, and clean `otool -L` verification per architecture.
