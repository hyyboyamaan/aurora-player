# ADR-0010: Offline-First Privacy, Zero Telemetry, and SQLite Persistence

- **Status**: Accepted
- **Date**: 2026-12-05

## Context

Users expect a local media player to work completely offline without ads, tracking, or accidental leakage of private file paths, URLs, or credentials in logs.

## Decision

1. Aurora Player (provisional codename) is ad-free, telemetry-free by default, open source, and fully functional offline for local playback.
2. Application logging must never emit raw user file paths, URLs, or credentials (redact or log sanitized identifiers/codes only).
3. Local state (settings, playlists, playback resume positions) is stored locally in SQLite via `src/persistence/`.
4. Signing keys, credentials, and media sample files must never be committed to the repository.

## Consequences

- No network access is required for core playback or persistence.
- Logging helpers and code reviews must treat user paths/URLs/credentials as sensitive data.
