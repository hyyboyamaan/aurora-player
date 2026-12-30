# ADR-0024: Opt-In Signed Update Notification (Slice 154)

- **Status:** Accepted
- **Date:** 2026-12-30
- **Related Slices:** 152, 154

## Context

Aurora Player is offline and telemetry-free by default. Users on unmanaged platforms (portable ZIPs/AppImages) may still want a manual/opt-in way to check if a security update is available without background updaters or tracking.

## Decision

1. **Off by Default (`UpdateCheckPolicy`):** No network request is ever made unless the user explicitly enables update checks or clicks "Check for Updates".
2. **Static Signed Metadata Only:** Fetches a single static HTTPS JSON document containing `{version, expiresAtUnixSec, downloadUrl, artifactSha256, signatureHex}` with zero client identifiers.
3. **Rollback & Freeze Protection (`UpdateMetadataVerifier`):** Verifies signature against a pinned public key, rejects expired metadata (`nowUnixSec > expiresAtUnixSec`), rejects version rollbacks (`version < currentVersion`), and enforces HTTPS public download URLs.
4. **No Auto-Execution:** Never downloads or executes code automatically; directs the user to the signed installer or OS store.
