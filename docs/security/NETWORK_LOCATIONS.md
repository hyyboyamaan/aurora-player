# Network Locations Threat Model (`Slice 113`)

## Scope

Opt-in browsing and playback from WebDAV-over-HTTPS shares (and OS-mounted SMB shares). **Disabled by default.**

## Threats & Mitigations

| Threat | Mitigation |
| --- | --- |
| **Credential theft** | Passwords/tokens are stored exclusively via `ICredentialStore` (`Slice 109`, `SensitiveString`); embedded URL credentials (`user:pass@host`) are rejected. |
| **MITM / rogue servers** | WebDAV requires `https://` with TLS verification ON; self-signed certificates require explicit Trust-On-First-Use (TOFU) fingerprint approval. |
| **SSRF / LAN abuse** | Requires explicit `"Network locations"` opt-in AND per-session host confirmation (`Slice 108`). |
| **Path traversal / symlink escapes** | Any `..` segment, NUL byte, control character, or symlink entry in a remote directory listing is rejected. |
| **Huge listings / DoS** | Directory browsing caps entries at `5,000` and XML response size at `2 MiB` with DTD/entity expansion disabled. |
| **Unintended library scanning** | Scanning network locations into the local SQLite catalog requires a separate explicit opt-in (`scanNetworkLocationsEnabled = false` by default). |
