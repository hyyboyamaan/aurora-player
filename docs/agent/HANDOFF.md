# HANDOFF.md — Current Operational State & Continuity

## 1. Handoff Metadata

- **Last Updated**: `2026-12-25`
- **Current Branch**: `main`
- **Latest Verified Commit**: `2d05184` *(Slice 080; memory sync commit follows)*
- **Current Milestone**: Phase 5 Batch `073`–`080` Complete (locally verified; awaiting operator CI check)
- **Current Phase**: `P5` (Phase 5 — Desktop platform integration)
- **Current Slice**: `null` (no slice `in_progress`)

## 2. Overall Progress

Source of truth: `docs/agent/states.json`

- **Total Slices**: `179` (`162` core + `17` addendum)
- **Completed (`done`)**: `80` (`44.7%`) — Slices `001`–`080`
- **Pending (`pending`)**: `99` — Slices `081`–`179`
- **In Progress (`in_progress`)**: `0`
- **Blocked (`blocked`)**: `0`

## 3. Recently Completed Work

Completed in the **Slices 073–080** Phase 5 batch (each slice committed individually):
- **Slice 073 (`3b5b605`) — Windows packaging & installer**: `docs/decisions/0014-windows-installer-technology.md`, `packaging/windows/{aurora-setup.iss,THIRD_PARTY_NOTICES.txt}`, `tools/scripts/package-windows.ps1`, `docs/qa/WINDOWS_INSTALL.md`, CI `windows-package` job. Clean-VM install/uninstall marked `BLOCKED` in `docs/qa/WINDOWS_INSTALL.md`.
- **Slice 074 (`3424e3e`) — Windows shell integration**: `WindowsShellIntegration.{hpp,cpp}`, `tests/platform/test_win_paths.cpp` (`platform.win_paths`), Inno Setup HKCU `OpenWithProgids` + `uninsdeletekey`.
- **Slice 075 (`bb331a0`) — macOS app bundle**: `packaging/macos/{Info.plist.in,Aurora.entitlements,bundle-macos.sh}`, `docs/decisions/0015-macos-arch-policy.md`, `docs/contributor/MACOS_NOTARIZATION.md`, `docs/qa/MACOS_BUNDLE.md` (`BLOCKED` on-Mac), `apps/desktop/{CMakeLists.txt,main.cpp}` (`MACOSX_BUNDLE` + `QFileOpenEvent`), CI `macos-bundle` job.
- **Slice 076 (`54a94d5`) — macOS security-scoped bookmarks**: `MacosBookmarks.{hpp,cpp}`, `src/platform/macos/MacosSecurityBookmarkBridge.mm`, `docs/decisions/0016-macos-sandbox-posture.md`, `docs/qa/MACOS_BOOKMARKS.md` (`BLOCKED` on-Mac), `tests/platform/test_macos_bookmarks.cpp` (`platform.macos_bookmarks`).
- **Slice 077 (`57ed4eb`) — Linux packaging baseline**: `docs/decisions/0017-linux-packaging-format.md`, `packaging/linux/org.example.aurora.{desktop,metainfo.xml,svg,yml}`, `docs/contributor/BUILD_LINUX_PACKAGES.md`, `docs/qa/LINUX_PACKAGING.md`, CI `desktop-file-validate` & `appstreamcli validate`.
- **Slice 078 (`81fce82`) — Linux portals & sandboxed file access**: `LinuxPortalAdapter.{hpp,cpp}`, `docs/qa/LINUX_SANDBOX.md`, `tests/platform/test_linux_portals.cpp` (`platform.linux_portals`).
- **Slice 079 (`0320110`) — Command line and file-association routing**: `CliParser.{hpp,cpp}`, `docs/user/CLI.md`, `tests/app/test_cli.cpp` (`app.cli`), `apps/desktop/main.cpp` CLI wiring.
- **Slice 080 (`2d05184`) — Single-instance behavior**: `SingleInstanceGuard.{hpp,cpp}` (`ILocalIpcChannel`, `<=64 KB` validated wire protocol, stale-lock & hung-primary recovery), `QtSingleInstanceChannel.{hpp,cpp}`, `tests/app/test_single_instance.cpp` (`app.single_instance`), `apps/desktop/main.cpp` single-instance wiring.

## 4. Current Work

No slice is currently in progress (`current_slice: null`).

## 5. Next Action

1. **Await operator GitHub Actions CI verification** for the pushed `073`–`080` commits on `main`.
2. **Next eligible slice**: **Slice 081 — Desktop audio device handling** (`docs/AI_AGENT_SLICES.md`, Phase 5 Desktop).

## 6. Outstanding Issues

- **Platform Hardware QA (`BLOCKED`)**: Clean-VM Windows installer, physical Mac bundle/bookmark checks, live X11/Wayland Linux packaging/portal checks, and Android `libmpv.so` codec playback remain marked `BLOCKED` in their respective `docs/qa/*.md` matrices.
- **Remote CI Status**: Awaiting operator verification after push.

## 7. Verification and CI Status

All local checks below ran **after the final code edit** on `2026-12-25`:
- **Desktop Build (`cmake --build --preset dev-debug -j 2`)**: **PASSED (`exit 0`)**
- **Full CTest (`ctest --preset dev-debug --output-on-failure`)**: **PASSED (`71/71`, `100%`)**
- **Boundary / Format / QML Lint / Token Lint / Contrast / Dependency Pins / Action Pins**: **ALL PASSED (`exit 0`; `17/17` GitHub Action pins verified)**
- **Remote GitHub Actions CI**: **Awaiting operator verification**.
