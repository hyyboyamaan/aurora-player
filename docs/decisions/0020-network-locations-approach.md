# ADR-0020: Network Locations Implementation Approach (`Slice 113`)

- **Status**: Accepted
- **Date**: `2026-12-30`

## Decision

1. **OS-Mounted Shares Preferred**: Local OS-mounted SMB/NFS paths are treated as standard filesystem directories with no custom protocol code.
2. **WebDAV over HTTPS First**: Remote browsing targets WebDAV over `https://` via vetted HTTP/TLS transport (and `libmpv` playback), rejecting hand-rolled SMB protocol implementations.
3. **Default OFF**: Both `networkLocationsEnabled` and `scanNetworkLocationsEnabled` default to `false`.
4. **Zero Plaintext Credentials**: Credentials are stored via `ICredentialStore` (`Slice 109`), keyed by opaque location ID, never embedded in URLs or `settings.json`.
