# HANDOFF.md — Current Operational State & Continuity

## 1. Handoff Metadata

- **Last Updated**: `2026-12-30`
- **Current Branch**: `main`
- **Latest Verified Commit**: `6efe910` *(Slice 116; Slice 117 + memory sync commit follows)*
- **Current Milestone**: **Phase 8 Complete (`109`–`117`)**; ready for **Slice 118 — Plugin threat model and API proposal** (Phase 9)
- **Current Phase**: `P8` (Phase 8 — Network, subtitles, and advanced I/O) -> `P9` next
- **Current Slice**: `null` (no slice `in_progress`)

## 2. Overall Progress

Source of truth: `docs/agent/states.json`

- **Total Slices**: `179` (`162` core + `17` addendum)
- **Completed (`done`)**: `117` (`65.4%`) — Slices `001`–`117`
- **Pending (`pending`)**: `62` — Slices `118`–`179`
- **In Progress (`in_progress`)**: `0`
- **Blocked (`blocked`)**: `0`

## 3. Recently Completed Work

Completed in the **Slices 109–117** Phase 8 batch (each slice committed individually):
- **Slice 109 (`ec1f778`) — Credential store abstraction**: `SensitiveString`, `ICredentialStore`, `SessionOnlyCredentialStore`, `PlatformCredentialStore` (Win32 Credential Manager + session fallback), `docs/security/CREDENTIALS.md` (`platform.credentials`).
- **Slice 110 (`adda6f8`) — Subtitle discovery design**: `docs/decisions/0019-subtitle-provider-abstraction.md` & `ISubtitleProvider.hpp`.
- **Slice 111 (`729f450`) — Subtitle search and download**: `SubtitleProviderService` (master switch off by default, consent gate, key redaction, 2 MiB & extension trust caps) (`app.subtitle_provider`).
- **Slice 112 (`e878e8a`) — Streaming protocol expansion**: `docs/architecture/PROTOCOLS.md` & `StreamingProtocolPolicy` (`protocol_whitelist`, RTSP opt-in, HLS live/variant) (`playback.protocols`).
- **Slice 113 (`7fb3832`) — SMB/WebDAV network locations**: `docs/security/NETWORK_LOCATIONS.md`, `ADR-0020`, `NetworkLocationsManager` (`catalog.net_locations`).
- **Slice 114 (`ed930ac`) — DLNA/UPnP discovery**: `UpnpDiscoveryManager` (off by default, private LAN IPv4 check, DTD/ENTITY XML guards, URL re-validation) (`catalog.upnp`).
- **Slice 115 (`a6113bb`) — Casting feasibility spike**: `docs/decisions/0021-casting-feasibility.md` (`DEFER` decision, zero prototype code in release targets).
- **Slice 116 (`6efe910`) — Remote-control input**: `RemoteInputMapper` & generated `docs/user/INPUT.md` (`app.input_mapping`).
- **Slice 117 — Large-screen / TV-friendly mode**: `TvLayoutProfile`, `TvFocusNavigator`, `TvPlayerShell.qml`, `docs/qa/TV_FOCUS_MATRIX.md` (`ui.tv_focus`).

## 4. Current Work

No slice is currently in progress (`current_slice: null`).

## 5. Next Action

1. **Next eligible slice**: **Slice 118 — Plugin threat model and API proposal** (`docs/AI_AGENT_SLICES.md`, Phase 9 — Plugin system and extensibility; note entry condition requires threat model Slice 129 drafted and explicit gate review).

## 6. Outstanding Issues

- **Platform Hardware QA (`BLOCKED`)**: Manual hardware/VM QA checklists remain `BLOCKED` in `docs/qa/*.md` where physical hardware/live session is required.
- **Remote GitHub Actions CI**: Private-repo monthly quota exhausted until next billing cycle; local Windows `dev-debug` + WSL2 Ubuntu 24.04 (`ci-linux`, `asan`, `tsan`) provide local verification.

## 7. Verification and CI Status

- **Windows Full CTest (`ctest --preset dev-debug --output-on-failure`)**: Verified after `508089c` (see run output).
- **QML Lint / Token Lint / Boundary / Format / Dependency Pins / Action Pins / CINS Verify**: **ALL PASSED (`exit 0`)**.
