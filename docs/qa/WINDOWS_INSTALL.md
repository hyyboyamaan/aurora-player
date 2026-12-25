# Windows Packaging & Clean-VM Install Checklist (Slice 073)

- **Local Staging & Portable Zip (`2026-12-25`)**: Verified on Windows host via `tools/scripts/package-windows.ps1`.
- **Clean-VM Install/Uninstall**: `BLOCKED` (no clean Windows VM available in this environment; awaiting manual VM transcript).

## Clean-VM Checklist

1. Copy `aurora-player-0.1.0-windows-x64-setup.exe` to a clean Windows 10/11 VM.
2. Run per-user installer without admin elevation; verify Start Menu shortcut and `THIRD_PARTY_NOTICES.txt`.
3. Launch Aurora Player, play a synthetic fixture, then uninstall cleanly and verify no leftovers outside declared user data (`%APPDATA%\Aurora` / `%LOCALAPPDATA%\org.example.aurora`).
