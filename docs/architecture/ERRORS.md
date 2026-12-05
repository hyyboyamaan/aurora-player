# Error & Result Taxonomy — Aurora Player *(Provisional Codename)*

## 1. Design Principles

- **No cross-boundary exceptions**: Module boundaries return `aurora::domain::errors::Result<T, Error>` (and `Result<void, Error>`) instead of throwing exceptions.
- **User-safe keys vs. diagnostics**: Every `Error` separates a translatable, path-free `userMessageKey` (for UI localization) from `diagnosticDetail` (for logs/troubleshooting).
- **Redaction by default**: `Error::format()` redacts file paths (Windows, POSIX, UNC, `~/...`) and URLs (including embedded credentials/query tokens) via `redactSensitiveText()` unless the caller explicitly passes `includeRawDiagnostics = true`.
- **Zero Qt / libmpv coupling**: `src/domain/errors/` depends only on the C++20 standard library.

## 2. Error Categories & Code Ranges

| Category | Code Range | Purpose |
|---|---|---|
| `File` | `1000–1999` | Local filesystem open/read/write/permission/format errors |
| `Playback` | `2000–2999` | Engine init, media open, seek, decoder, track selection errors |
| `Platform` | `3000–3999` | OS adapters (media keys, power inhibit, native dialogs, permissions) |
| `Persistence` | `4000–4999` | SQLite open, query, migration, and corrupt-data errors |
| `Configuration` | `5000–5999` | Invalid settings, missing required config keys |
| `Network` | `6000–6999` | Opt-in stream reachability, timeouts, invalid URLs, HTTP errors |
| `Internal` | `9000–9999` | Unexpected internal invariant violations or unimplemented paths |

## 3. Result Combinators & Chaining

- `Result<T, Error>::ok(value)` / `Result<T, Error>::err(error)`
- `map(fn)`: transforms `T -> U` when `isOk()`, preserving `Error` when `isErr()`.
- `andThen(fn)`: chains `T -> Result<U, Error>` without nesting.
- `mapError(fn)`: translates/enriches `Error` across layer boundaries (e.g., wrapping an underlying `Error` via `Error::withCause(...)`).
- `retryable`: indicates whether an automated or user-triggered retry is meaningful (e.g., `NetworkTimeout` = `true`, `FileNotFound` = `false`).
