# Linux Portals & Sandbox Verification (Slice 078)

- **Status**: `BLOCKED` for live `flatpak run` desktop smoke tests (Windows host; unit tests `platform.linux_portals` pass).
- **Declared Minimal Permissions** (`packaging/linux/org.example.aurora.yml`):
  - `--share=ipc`, `--socket=wayland`, `--socket=fallback-x11`, `--device=dri`, `--socket=pulseaudio`, `--talk-name=org.freedesktop.ScreenSaver`.
  - `--filesystem=host` is **explicitly excluded**.
- **Document Portal Limitation**: Files opened via XDG Document Portal (`/run/user/<uid>/doc/...`) expose only the selected file, so sibling subtitle auto-discovery is disabled and users are prompted to load external subtitles explicitly.
