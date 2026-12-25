# ADR-0014: Windows Installer Technology (Inno Setup vs. WiX/MSI vs. NSIS vs. MSIX)

- **Status**: Accepted
- **Date**: 2026-12-25
- **Related Slices**: 073, 074, 152

## Context

Aurora Player needs a reproducible Windows installer and a separate portable `.zip` artifact. Requirements: per-user installation by default (no UAC/admin prompt), Start Menu shortcut, clean uninstaller, silent install support, bundling Qt 6 + `libmpv`/FFmpeg DLLs + `THIRD_PARTY_NOTICES.txt`, and compatibility with future Authenticode signing (Slice 152).

## Options Considered

1. **Inno Setup (`.iss`)** — *Chosen*:
   - Native `PrivilegesRequired=lowest` (per-user `%LOCALAPPDATA%\Programs\Aurora Player` without UAC), built-in `/VERYSILENT` silent install, clean uninstaller (`unins000.exe`), straightforward Pascal-script hooks for Slice 074 registry cleanup, and preinstalled on GitHub `windows-latest` runners (`iscc`).
2. **NSIS**: Similar per-user/silent support, slightly higher script verbosity for modern upgrades.
3. **WiX / MSI**: Enterprise-friendly, but higher XML maintenance overhead for MinGW/Qt DLL trees and per-user/per-machine dual-mode upgrades.
4. **MSIX**: Clean sandboxing, but requires trusted code-signing certificate for sideloading even during local QA (deferred to Slice 152).

## Decision

Use **Inno Setup (`packaging/windows/aurora-setup.iss`)** for the Windows installer and `Compress-Archive` (`tools/scripts/package-windows.ps1`) for the portable `.zip` build. Runtime dependencies (`Qt 6`, `libmpv`, `FFmpeg`, UCRT64 MinGW runtime DLLs) are staged dynamically via `windeployqt6.exe` alongside `THIRD_PARTY_NOTICES.txt` (avoiding static runtime mixing with dynamic LGPL/GPL `libmpv`).
