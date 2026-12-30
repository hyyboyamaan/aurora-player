# ADR-0019: Subtitle Provider Abstraction & Consent Design (`Slice 110`)

- **Status**: Accepted (Go gate passed for Slice 111)
- **Date**: `2026-12-30`

## Context

Aurora Player needs an optional, privacy-preserving way to search and download subtitles online without embedding third-party API keys, performing background lookups, or exposing user file paths.

## Decision

1. **Provider-Agnostic Interface (`ISubtitleProvider`)**:
   - Defined in `src/app/include/aurora/app/ISubtitleProvider.hpp` with `SubtitleSearchQuery`, `SubtitleSearchResult`, `SubtitleRateLimitHint`, and `SubtitleDownloadPayload`.
   - Zero provider-specific types leak above the adapter boundary.
2. **Explicit Consent Model**:
   - Online subtitle search is **off by default** and controlled by a visible `"Disable online subtitles"` master switch.
   - No background or automatic lookups ever occur.
   - Before any request is sent, the UI presents a preview of the exact metadata to be transmitted (optional OpenSubtitles-style movie hash, sanitized query title, and target language — never raw local file paths).
3. **Credential & API-Key Policy**:
   - No API keys or secrets are embedded in the repository or binary.
   - Users supply their own API credentials, stored exclusively via `ICredentialStore` (`Slice 109`, `SensitiveString`).
4. **Legal & Privacy Checklist**:
   - Provider ToS & API rate limits honored (`Retry-After` / backoff).
   - Required source attribution string (`attributionText`) displayed in search results.
   - Zero user telemetry or third-party tracking.
5. **Downloaded-Subtitle Trust Handling**:
   - Maximum payload size: `2 MiB`.
   - Allowed extensions only: `.srt`, `.vtt`, `.ass`, `.ssa` (case-insensitive).
   - Control characters (excluding `\n`, `\r`, `\t`) stripped and UTF-8 validated before passing to `SubtitleLoader` (`Slice 039`).
   - Cached only in an app-managed bounded subtitle cache when explicitly downloaded by the user.

## Consequences

- Slice 111 may implement one cleared provider adapter (`OpenSubtitlesV1Provider`) behind `ISubtitleProvider`, tested exclusively against recorded/mocked responses.
