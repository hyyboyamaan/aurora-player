# Aurora Player Portable Mode (Slice 172)

## 1. Enabling Portable Mode

- Create an empty file named `portable.marker` next to `aurora_desktop.exe` (or pass `--portable` on launch).
- All settings, SQLite library database, caches, logs, and user themes are stored strictly inside `./data/` next to the executable.

## 2. Guarantees & Read-Only Media

- Portable mode **never** writes to the Windows Registry, file associations, or `aurora://` URI registrations.
- If the portable drive is read-only (e.g., a locked USB drive), Aurora reports an explicit error rather than silently writing to your OS user profile.

## 3. Moving, Backing Up & Deleting

- Copy or back up the entire Aurora folder (including `data/`) to another drive or PC.
- To delete Aurora Portable cleanly, delete the folder.
