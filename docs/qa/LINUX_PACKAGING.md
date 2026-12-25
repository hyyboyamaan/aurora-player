# Linux Packaging & Desktop Environment Checklist (Slice 077)

- **Status**: `BLOCKED` for live X11/Wayland desktop checks (Windows host has no WSL/Docker; `desktop-file-validate` & `appstreamcli validate` run in Linux CI).

| Check | Expected | Result |
|---|---|---|
| `desktop-file-validate` & `appstreamcli validate` | Exit 0 in `ci-linux` | `PENDING` (runs in GitHub Actions) |
| Ubuntu LTS (X11 & Wayland) | Install, launch, play fixture | `BLOCKED` |
| Fedora (X11 & Wayland) | Install, launch, play fixture | `BLOCKED` |
