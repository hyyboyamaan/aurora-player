# Aurora Player Threat Model (Draft for Phase 9 Entry)

- **Status**: Draft (full Slice 129 verification scheduled in Phase 11)
- **Date**: `2026-12-30`

## Trust Boundaries

1. **Untrusted Media & Subtitle Files**: Demuxed/decoded inside `libmpv`/`FFmpeg` with bounded metadata extraction (`Slice 086`).
2. **Untrusted Network Inputs**: Off by default (`Slices 108, 111–114`), scheme allow-listed (`http`/`https`), TLS verified, credentials isolated in `ICredentialStore` (`Slice 109`).
3. **Untrusted Plugins (`Phase 9`)**: **Disabled by default**; zero in-process native code (`dlopen`/`LoadLibrary` forbidden); deny-by-default capability broker with resource limits (`Slices 118–123`).
