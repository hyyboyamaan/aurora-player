# Credential Storage Threat Model (`Slice 109`)

## Assets Protected

- Network share passwords/tokens (SMB/WebDAV, Slice 113)
- User-supplied subtitle provider API keys (Slice 111)

## Security Invariants

1. **Plaintext Prohibition**: Secrets must never be written to `settings.json`, SQLite, logs, crash dumps, or user data exports.
2. **Fail-Safe Degradation**: When a platform secure backend (Windows Credential Manager, macOS Keychain, Linux Secret Service, Android Keystore) is unavailable, Aurora refuses to persist secrets to disk and falls back to **session-only memory** (`SessionOnlyCredentialStore`) with a clear user notice.
3. **Memory Hygiene**: Secrets are wrapped in `SensitiveString`, which explicitly zeroes its internal buffer upon destruction and redacts to `"[REDACTED]"` in diagnostics.

## Threat Matrix

| Threat | Mitigation |
| --- | --- |
| Local unprivileged malware / other users | Delegated to per-user OS keystore (Windows DPAPI/Credential Manager, Keychain, libsecret, Android Keystore). |
| Unencrypted backups / exports | Credentials are excluded from SQLite, settings JSON, and `DataPortabilityManager` exports. |
| Swap / memory scraping | `SensitiveString` zeroes buffers immediately on release; avoid copying secrets into long-lived `QString`s. |
| Log / crash leakage | `Redaction` and `SensitiveString::redactedPlaceholder()` ensure secrets are never logged. |
