# HANDOFF.md — Current Operational State & Continuity

## 1. Handoff Metadata

- **Last Updated**: `2026-12-25`
- **Current Branch**: `main`
- **Latest Verified Commit**: `68943a8` *(followed by local `AndroidIntentSanitizer.hpp` GCC `-Werror` fix + WSL2 `ci-linux`/`asan`/`tsan` verification)*
- **Current Milestone**: Phase 5 Batch `073`–`080` Complete (`ci-linux`, `asan`, `tsan` all `67/67` verified in WSL2)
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
- **WSL2 Ubuntu 24.04 Linux CI Environment**: Installed Ubuntu 24.04 build/media/lint packages and built pinned `Qt 6.12.1 + libplacebo v7.387.0 + libmpv v0.42.0` in `/home/administrator/aurora-deps` (source synced in `/home/administrator/aurora-src`).
- **Linux `ci-linux`, `asan`, and `tsan` All Green**: Fixed `-Werror=missing-field-initializers` in `src/platform/include/aurora/platform/AndroidIntentSanitizer.hpp`; all three Linux CI presets (`ci-linux` 67/67, `asan` 67/67, `tsan` 67/67 with `setarch x86_64 -R`), `qmllint`, `desktop-file-validate`, and `appstreamcli validate` passed.

## 5. Next Action

1. **Next eligible slice**: **Slice 081 — Desktop audio device handling** (`docs/AI_AGENT_SLICES.md`, Phase 5 Desktop).

## 6. Outstanding Issues

- **Platform Hardware QA (`BLOCKED`)**: Clean-VM Windows installer, physical Mac bundle/bookmark checks, live X11/Wayland Linux packaging/portal checks, and Android `libmpv.so` codec playback remain marked `BLOCKED` in their respective `docs/qa/*.md` matrices.
- **Remote CI Status**: Awaiting operator verification after push.

## 7. Verification and CI Status

All local checks below ran **after the final code edit** on `2026-12-25`:
- **Desktop Build (`cmake --build --preset dev-debug -j 2`)**: **PASSED (`exit 0`)**
- **Full Windows CTest (`ctest --preset dev-debug --output-on-failure`)**: **PASSED (`71/71`, `100%`)**
- **WSL2 Linux `ci-linux` (`ctest --preset ci-linux -LE needs-hw`)**: **PASSED (`67/67`, `100%`, `13.93 sec`)** + `qmllint` (`0` warnings) + `desktop-file-validate` + `appstreamcli validate`
- **WSL2 Linux `asan` (`ctest --preset asan -LE needs-hw`)**: **PASSED (`67/67`, `100%`, `25.67 sec`)**
- **WSL2 Linux `tsan` (`setarch x86_64 -R ctest --preset tsan -LE needs-hw`)**: **PASSED (`67/67`, `100%`, `28.37 sec`)**
- **Boundary / Format / QML Lint / Token Lint / Contrast / Dependency Pins / Action Pins**: **ALL PASSED (`exit 0`; `18/18` GitHub Action pins verified)**
- **Remote GitHub Actions CI**: Blocked by GitHub private-repo monthly quota; `windows-package` & `macos-bundle` gated to `workflow_dispatch`/tags in `68943a8`.
