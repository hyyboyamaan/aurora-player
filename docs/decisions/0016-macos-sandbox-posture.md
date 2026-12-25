# ADR-0016: macOS Sandbox Posture (Direct Distribution vs. App Sandbox)

- **Status**: Accepted
- **Date**: 2026-12-25
- **Related Slices**: 075, 076, 082, 152

## Decision

Target **Hardened Runtime (non-App-Store direct distribution)** first using `packaging/macos/Aurora.entitlements`, while keeping all file-bookmark persistence behind `MacosBookmarkManager` / `IMacosBookmarkBackend` (`src/platform/macos/`) so an App-Sandbox build can be enabled later without touching `src/domain/` or `src/app/`.
