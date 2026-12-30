# Installer Upgrade & Uninstall Matrix (Slice 153)

## 1. User-Data Retention Policy

- **Removed on Uninstall:** Application binaries, desktop/Start Menu shortcuts, and file-association registrations.
- **Preserved by Default:** User settings (`settings.json`), SQLite catalog/history DB (`aurora.db`), and playlists under the profile directories documented in [DATA_LOCATIONS.md](../user/DATA_LOCATIONS.md).
- **Opt-In Full Removal:** Installers offer an explicit opt-in checkbox (or manual profile folder deletion documented in [README.md](../user/README.md)) to purge user data.

## 2. Upgrade, Migration & Rollback Policy

- SQLite catalog & settings migrations run inside atomic transactions (`SQLite WAL`, Slice 084/135) so an interrupted upgrade rolls back cleanly to the prior schema version without corrupting user data.
- Downgrading to an older app version with an incompatible schema warns the user and blocks automatic destructive migration.

## 3. Clean-VM Test Matrix (Release QA Sign-Off)

| Scenario | Windows (Inno) | macOS (DMG) | Linux (AppImage/.deb) | Android (APK/AAB) |
|---|---|---|---|---|
| Fresh install & first launch | Pending VM QA | Pending VM QA | Pending VM QA | Pending device QA |
| Upgrade N-1 -> N (data preserved) | Pending VM QA | Pending VM QA | Pending VM QA | Pending device QA |
| Interrupted migration rollback | Covered (`persistence.sqlite`) | Covered (`persistence.sqlite`) | Covered (`persistence.sqlite`) | Covered (`persistence.sqlite`) |
| Uninstall (keep user data) | Pending VM QA | Pending VM QA | Pending VM QA | N/A (OS uninstall wipes app dir) |
| Uninstall (opt-in purge data) | Pending VM QA | Pending VM QA | Pending VM QA | OS Clear Data |
| Clean reinstall after uninstall | Pending VM QA | Pending VM QA | Pending VM QA | Pending device QA |
