# Aurora Player Plugin SDK (Slice 123)

> [!IMPORTANT]
> Experimental plugins are **disabled by default** (`pluginsEnabled = false`). Aurora Player never loads arbitrary in-process native shared libraries (`dlopen` / `LoadLibrary`); see [ADR-0022](../decisions/0022-plugin-isolation-runtime.md) and [PLUGINS.md](../security/PLUGINS.md).

## 1. Architecture & Lifecycle

Every plugin runs inside an isolated `IPluginRuntime` supervised by `PluginHost` and mediates every host interaction through `CapabilityBroker`:

1. **`Unloaded`**: Manifest parsed (`parsePluginManifest`), validated (`validatePluginManifest`), package entries checked (`validatePackageEntries`), content SHA-256 verified (`verifyContentHash`), and publisher signature verified (`IPluginSignatureVerifier`).
2. **`Running`**: User enables the master plugin switch and grants explicit per-capability consent in `PluginsSettingsPage.qml` / `PluginManagerModel`.
3. **`Stopped`**: Clean unload via `PluginHost::stop()` or user disable.
4. **`Faulted`**: Any budget breach or runtime error immediately unloads the plugin, records a redacted fault reason, and blocks silent re-enable loops (`maxRestarts = 3` with exponential backoff).

## 2. Manifest Reference (`manifest.json`)

| Field | Type | Constraints |
|---|---|---|
| `id` | string | Reverse-DNS / slug `[a-z0-9][a-z0-9._-]{2,63}` |
| `name` | string | 1..128 chars |
| `version` | string | Strict `MAJOR.MINOR.PATCH` semver (downgrades blocked) |
| `author` | string | 1..128 chars |
| `apiVersion` | uint | Must equal `kSupportedPluginApiVersion` (`1`) |
| `minAppVersion` | string | Strict `MAJOR.MINOR.PATCH` semver |
| `requestedCapabilities` | string[] | Subset of allow-listed capabilities, max 16, no duplicates |
| `entryPoint` | string | Safe relative path (no `..`, symlinks, or drive letters) |
| `contentSha256` | string | 64 lowercase hex characters of entryPoint payload |

## 3. Allow-Listed Capabilities

| Capability ID | Plain-Language Description |
|---|---|
| `playback.read_state` | Read current playback state (playing, paused, position) |
| `playback.read_metadata` | Read title and artist metadata of the active media item |
| `ui.now_playing_badge` | Display an attributed status badge (`Plugin: <name>`) in the player UI |
| `network.allowlisted_http` | Send HTTPS requests only to explicitly approved public hosts (SSRF/private IPs blocked) |
| `storage.plugin_kv` | Store small plugin settings in an isolated private container |

## 4. Resource & IPC Limits

- **Memory Cap**: `16 MiB`
- **CPU / Step Budget**: `100,000` steps / `50 ms` per dispatch
- **Output / IPC Frame Cap**: `64 KiB` (`65,536` bytes)
- **Dispatch & Broker Rate Limit**: `60` calls/second
- **IPC Framing**: Length-prefixed versioned binary frame (`kIpcProtocolVersion = 1`) with strictly monotonic `sequenceId` replay protection.

## 5. Signing & Verification

Signatures cover `canonicalManifestPayload(manifest)` bound to a trusted publisher key registered in `TrustedPublisherStore` (`aurora-sha256-keyed-v1` in the prototype verifier). Revoking a publisher immediately invalidates future installs/verifications.

## 6. Debugging & Audit Log

- All capability decisions (allowed and denied) are recorded in `CapabilityBroker::auditLog()` with redacted details (no raw user paths, URLs, or credentials).
- Run the plugin unit/security suites locally:
  ```powershell
  ctest --preset dev-debug -R "^(plugins\.|ui\.plugin_ui$)" --output-on-failure
  ```

## 7. API Stability & Security Guidance

- `apiVersion` increments only on breaking manifest or IPC protocol changes; additive capabilities bump minor app versions.
- Never request capabilities your plugin does not use; users see plain-language consent prompts per capability and can revoke any grant mid-session.
- Never embed secrets, credentials, or unpinned third-party binaries in plugin packages.

## 8. Fresh-Checkout Walkthrough

See [`examples/plugins/now-playing-sample/`](../../examples/plugins/now-playing-sample/README.md) for a minimal sample manifest and verification walkthrough.
