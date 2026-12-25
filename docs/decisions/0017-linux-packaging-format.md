# ADR-0017: Linux Packaging Format (Flatpak Primary, AppImage/Distro Secondary)

- **Status**: Accepted
- **Date**: 2026-12-25
- **Related Slices**: 077, 078

## Decision

Adopt **Flatpak** (`packaging/linux/org.example.aurora.yml`) as the primary cross-distro Linux packaging format because it provides reproducible Qt 6 + `FFmpeg` + `libmpv` runtimes, GPU/VA-API driver integration, and XDG Desktop Portal sandboxing without `--filesystem=host`. AppImage and native `.deb`/`.rpm` packages are secondary targets.
