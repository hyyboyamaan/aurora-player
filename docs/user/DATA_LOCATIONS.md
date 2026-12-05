# User Data & Settings Locations — Aurora Player *(Provisional Codename)*

## 1. Per-Platform Config Directories

Resolved via `aurora::app::storage::resolveSettingsConfigDirectory(IPlatformInfo)`:

| Platform | Location |
|---|---|
| **Windows** | `%APPDATA%\AuroraPlayer` |
| **macOS** | `~/Library/Application Support/AuroraPlayer` |
| **Linux** | `$XDG_CONFIG_HOME/AuroraPlayer` (fallback: `~/.config/AuroraPlayer`) |
| **Android** | App-private internal storage (`<filesDir>/config`) |

## 2. Crash-Safe Persistence & Recovery

- **Primary file**: `settings.json`
- **Atomic write**: `settings.json.tmp` -> `fsync`/`_commit` -> atomic rename to `settings.json`.
- **Backup**: Previous valid `settings.json` is preserved as `settings.json.bak` before each write.
- **Corruption recovery**: Unreadable or malformed `settings.json` files are quarantined as `settings.corrupt.<epochMs>.json`, `.bak` (or defaults) is restored, and a non-fatal warning is surfaced.
- **Privacy**: `settings.json` stores **no absolute user file paths**. Any future path-valued setting (e.g., an opt-in library root) must be explicitly documented here.
