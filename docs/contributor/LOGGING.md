# Logging Rules & Abstraction

All modules log through `aurora::domain::logging::ILogger` so future redaction and diagnostic export (Slice 130) have a single choke point.

## 1. Hard Privacy Rules

- **NEVER** log raw user file paths, stream URLs, query tokens, credentials, or PII.
- **ALWAYS** wrap potentially sensitive values in `Sensitive<T>` (e.g., `Sensitive<std::string>(path)`), which formats as `"<redacted>"` in `operator<<` and `makeField(...)` unless explicitly unwrapped via `unsafeUnwrap()`.
- **No file output yet**: Slice 014 provides `NullLogger`, `InMemoryLogger` (for tests), and `ConsoleLogger`. File sinks and rotation are out of scope until later slices.

## 2. Levels, Categories, and Structured Fields

- **Levels**: `Trace`, `Debug`, `Info`, `Warn`, `Error`, `Off`.
- **Category tags**: Short subsystem identifiers (e.g., `"domain.queue"`, `"playback.mpv"`, `"persistence.sqlite"`).
- **Structured fields**: Use `makeField("key", value)` instead of string concatenation.
- **Lazy evaluation**: Prefer `AURORA_LOG_TRACE` / `AURORA_LOG_DEBUG` / `AURORA_LOG_INFO` / `AURORA_LOG_WARN` / `AURORA_LOG_ERROR` so field expressions are not evaluated when the log level is disabled.

## 3. Dependency Boundary

`src/domain/logging/` depends only on the C++20 standard library (no Qt, no `libmpv`).
