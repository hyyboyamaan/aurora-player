# Plugin System Threat Model & API Proposal (`Slice 118`)

## Posture

Plugins are **disabled by default** (`pluginsEnabled = false`). Arbitrary in-process native shared-library loading (`dlopen`, `LoadLibrary`, Qt plugins from user directories) is **strictly forbidden**.

## Assets & Attacker Models

- **Assets**: User media library & paths, OS credentials (`Slice 109`), playback stability, UI integrity, CPU/RAM/battery.
- **Attackers**: Malicious plugin author, compromised plugin update, supply-chain dependency compromise, confused-deputy UI spoofing.

## Abuse Cases & Mitigations

| Abuse Case | Mitigation |
| --- | --- |
| Data exfiltration | Deny-by-default capabilities (`read-playback-state`, `add-subtitle`, `read-metadata`, `network-host-X`, `ui-panel`); no ambient filesystem or socket access. |
| Resource exhaustion (CPU/RAM/spam) | Per-call instruction/time budget (`50 ms`), memory cap (`16 MiB`), message rate limit (`60/s`), output cap (`64 KiB`), supervisor backoff. |
| UI spoofing / clickjacking | Plugin-contributed UI is visibly badged (`Plugin: <name>`) and cannot overlay core transport controls or security/consent dialogs. |
| Privilege escalation / confused deputy | All host calls pass through `CapabilityBroker` (`Slice 121`) with immediate revocation and durable audit log. |

## API Versioning & Go/No-Go Gate

- **Semver**: `apiVersion` (`1.0.0`); breaking changes bump major version; deprecated APIs supported for at least one minor release.
- **Go/No-Go Gate**: Plugin loading remains disabled until manifest validation (`119`), constrained host (`120`), and capability broker (`121`) pass all hostile-sample tests.
