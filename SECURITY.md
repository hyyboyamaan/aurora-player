# Security Policy

## 1. Supported Versions

| Version / Branch | Security Support Status |
|---|---|
| `main` (Phase 0 / pre-release) | *Pre-release — best-effort fixes only; release support matrix TBD* |

## 2. Reporting a Vulnerability

Please do **not** open public GitHub issues for suspected security vulnerabilities.

- **Private Reporting Channel**: `[PRIVATE SECURITY REPORTING CHANNEL PLACEHOLDER — TBD]` *(e.g., GitHub Private Vulnerability Reporting once repository hosting is configured)*

### Provisional Response-Time Goals

- **Initial acknowledgment**: within **48 hours** *(provisional)*
- **Triage & severity assessment**: within **7 calendar days** *(provisional)*
- **Coordinated disclosure**: agreed with the reporter once a fix is verified.

## 3. Security Scope

Security reports are especially welcome for issues affecting:

1. **Malicious media files & containers** (crafted MKV/MP4/audio streams triggering crashes, memory corruption, or hangs).
2. **Subtitle parsers & renderers** (malformed SRT/ASS/VTT inputs).
3. **Playlists & manifest parsers** (path traversal, uncontrolled resource expansion, or crafted M3U/M3U8 inputs).
4. **User-supplied URLs & network streams** (SSRF-like redirects, credential leakage in logs, unsafe scheme handling).
5. **Updates, installers & packaging** (signature verification, privilege escalation, or supply-chain integrity).

See [`CONTRIBUTING.md`](CONTRIBUTING.md) and [`AGENTS.md`](AGENTS.md) for secure-coding invariants.
