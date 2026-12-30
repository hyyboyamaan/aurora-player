# Aurora Player Threat Model (Slice 129)

- **Status:** Active (Living Document)
- **Method:** STRIDE
- **Last Reviewed:** `2026-12-30`
- **Review Cadence:** Every release candidate (gate item in Slice 155)
- **Vulnerability Reporting:** See [SECURITY.md](../../SECURITY.md)

## 1. Data-Flow Diagram & Trust Boundaries

```mermaid
flowchart LR
    U["User / OS Shell / Drag-Drop / Android Intent"] -->|"Untrusted Paths & URIs"| V["Central Input Validators (Slice 131)"]
    NET["Network Streams / Subtitles / UPnP / Plugins"] -->|"Untrusted Remote Data"| V
    V -->|"Validated MediaLocator"| APP["Application & Domain Layer (C++20, Standard User)"]
    APP -->|"IPC / Single-Instance"| IPC["Local Socket / Argv Gate (Slice 078)"]
    APP -->|"PlaybackEngine ABI"| MPV["libmpv / FFmpeg Sandbox Boundary"]
    APP -->|"SQLite WAL"| DB["Local Catalog & Settings DB"]
    APP -->|"OS Keystore API"| CRED["Credential Store (Slice 109)"]
    APP -->|"IPluginRuntime + CapabilityBroker"| PLUG["Plugin Sandbox (Disabled by Default, Phase 9)"]
    UPD["Signed Release / Update Manifest"] -->|"Signature + Hash Check"| APP
```

## 2. Trust Boundaries & Privileges

1. **Untrusted Input Boundary**: CLI arguments, drag-drop URLs, `.m3u`/JSON playlists, `.srt`/`.ass` subtitles, UPnP XML responses, Android intents, and single-instance IPC payloads all cross from untrusted callers into `src/app/` and `src/domain/`.
2. **Engine / Codec Boundary**: `libmpv` and `FFmpeg` parse complex binary media containers/codecs inside `src/playback/mpv/` only (`check_boundaries.ps1` enforced). **Policy:** Engine/codec CVEs are mitigated by rapid dependency updates (`tools/scripts/verify-mpv-hash.py`, Slice 142 SLA) rather than custom in-app demuxers.
3. **Storage & Credential Boundary**: Secrets never enter logs, settings JSON, or SQLite (`ICredentialStore` uses OS keyring or session-only memory, Slice 109).
4. **Plugin Sandbox Boundary**: Plugins are **disabled by default**; no `dlopen`/`LoadLibrary`; `CapabilityBroker` + `PluginHost` enforce allow-listed capabilities and resource caps (Slices 118–123).

## 3. STRIDE Threat Registry

| ID | Category | Threat | Severity (L x I) | Existing / Planned Mitigation | Residual Risk | Owner | Slice(s) |
|---|---|---|---|---|---|---|---|
| TM-01 | Tampering / EoP | Malicious media container exploiting libmpv/FFmpeg parsers | Medium x High = **High** | Isolate `libmpv` behind `PlaybackEngine`; pin hashes; rapid codec/engine CVE updates; ASan/UBSan CI | Codec 0-days before upstream patch | Playback Maintainer | 021, 133, 142 |
| TM-02 | Spoofing / Tampering | Subtitle injection (malicious ASS tags, huge font/memory exhaustion) | Medium x Medium = **Medium** | Bounded subtitle file size (2 MiB), extension allow-list, ASS override policy, engine bounds | Complex ASS layout edge cases | App / Playback Maintainer | 034, 111, 131 |
| TM-03 | Tampering / Info Disclosure | Playlist (`.m3u` / `.json`) path traversal (`..`, UNC, symlink escape) | Medium x High = **High** | Central path normalization, traversal rejection, symlink policy, archive entry limits | User-chosen external links if explicitly opened | App / Catalog Maintainer | 059, 087, 131 |
| TM-04 | Tampering / Info Disclosure | URL / SSRF abuse (`file://`, `127.0.0.1`, `169.254.169.254`, IDN homographs) | Medium x High = **High** | Central URL validator, scheme allow-list, private/link-local IP block for remote plugins/UPnP, homograph flagging | Misconfigured local LAN server | Security / Network Maintainer | 112, 114, 121, 131 |
| TM-05 | Info Disclosure | Credential / token / path leakage in logs or diagnostics | High x Medium = **High** | Sink-level `redactSensitiveText` (URLs -> scheme+host, paths/tokens redacted), opt-in export preview | User manually sharing unredacted external capture | Security Maintainer | 014, 109, 130 |
| TM-06 | Tampering | Supply-chain compromise (unpinned deps, unverified GitHub Actions) | Low x Critical = **High** | `check-pins.py`, `verify-action-pins.py`, SHA-256 verification, OSV/NVD gate & waiver expiry | Upstream maintainer compromise | Release / CI Maintainer | 003, 030, 142 |
| TM-07 | Tampering | Update or plugin package tampering / downgrade | Low x High = **Medium** | Signature verification (`IPluginSignatureVerifier`), SHA-256 content checks, SemVer downgrade block, signed releases | Compromised publisher key until revoked | Security / Release Maintainer | 119, 152, 154 |
| TM-08 | EoP / DoS | Local privilege or single-instance IPC abuse / command injection | Low x High = **Medium** | Zero `system()`/`popen()`/`QProcess` shell strings (CI banned-pattern guard), bounded IPC frames, argv-only launches | Local same-user process tampering | Platform Maintainer | 078, 121, 131 |

## 4. Vulnerability Handling, Triage SLAs & Backport Policy

- **Reporting:** Private reporting channel defined in [SECURITY.md](../../SECURITY.md).
- **Triage SLAs:**
  - **Critical / High:** Acknowledge within `48 hours`; patch or mitigation advisory within `7 days`.
  - **Medium / Low:** Acknowledge within `5 business days`; scheduled for next minor release.
- **Backport Policy:** Security fixes for Critical/High issues are backported to the current supported release branch and shipped with updated dependency pins and regression tests.

## 5. Custom URI Scheme (`aurora://`, Slice 173)

- **Trust Boundary:** External OS/browser launches invoking `aurora://<action>` are treated as **untrusted input**.
- **Opt-in & Portable Isolation:** Registration is **disabled by default** (`enabled = false`) and **forbidden in portable mode** (`PortableModeResolver::allowsSystemRegistrations() == false`).
- **Strict Allowlist:** Only `aurora://open?url=<percent-encoded-url>` is accepted with no additional query parameters.
- **Validation & Redaction:** Decoded target URLs must pass `aurora::domain::security::validateSafeUrl` (`http`/`https` only, no `file://`, no local filesystem paths, no `user:pass@` userinfo) and `inspectUrlDisplaySafety` for IDN/homograph risk surfacing. Raw URLs are never logged.
