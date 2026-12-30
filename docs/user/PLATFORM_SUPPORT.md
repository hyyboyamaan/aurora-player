# Platform Support & Parity Matrix (Slice 161)

Generated from `tools/release/platform-parity.json`.

| Feature | Windows | macOS | Linux | Android | Gap Classification | Owner |
|---|---|---|---|---|---|---|
| Local Playback (libmpv) | full | full | full | full | `none` | `playback` |
| Hardware Decode | full (d3d11va) | full (videotoolbox) | full (vaapi/vdpau) | full (mediacodec) | `platform-native` | `playback` |
| Subtitles & Styling | full | full | full | full | `none` | `playback` |
| Library & SQLite Catalog | full | full | full | full | `none` | `catalog` |
| Network Streams / UPnP | full | full | full | partial | `platform-sandbox` | `network` |
| Picture-in-Picture (PiP) | unsupported (see 164) | unsupported | unsupported | full (Slice 069) | `deliberate-roadmap` | `ui` |
| System Media Keys / MPRIS | full (SMTC) | full (NowPlaying) | full (MPRIS) | full (MediaSession) | `platform-native` | `platform` |
| File Access & Permissions | full (Win32) | full (Bookmarks) | full (XDG Portal) | full (SAF) | `platform-native` | `platform` |
| Signed Installers / Packages | partial (Inno unsigned) | partial (App unsigned) | full (AppImage/.deb) | partial (Debug APK) | `release-certs` | `release` |
| Accessibility (WCAG 2.2 AA) | full | full | full | full | `none` | `a11y` |
