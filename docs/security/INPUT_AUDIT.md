# Untrusted-Input Security Audit (Slice 131)

| Entry Point | Validator Used | Test Reference |
|---|---|---|
| Local file open / CLI / Drag-drop | `validateSafePath` + `MediaLocator` | `domain.input_validation`, `app.cli`, `ui.dragdrop` |
| Playlist import (`.m3u` / `.json`) | `validateSafePath` / `validateSafeUrl` | `app.m3u`, `catalog.playlist_store` |
| External subtitles & remote subtitle download | `validateSafePath` + `SubtitleProviderService` | `app.ext_subs`, `app.subtitle_provider` |
| Network streams & UPnP / SMB / WebDAV | `validateSafeUrl` + `StreamingProtocolPolicy` | `playback.protocols`, `catalog.net_locations`, `catalog.upnp` |
| Plugin packages & manifests | `validateArchiveEntry` + `PluginManifest` | `plugins.plugin_manifest`, `domain.input_validation` |
| Android external intents | `AndroidIntentSanitizer` + `validateSafeUrl` | `platform.android_intents` |
| Single-instance IPC | Bounded payload + `SingleInstanceGuard` | `app.single_instance` |
| External process / SQL / dynamic loading | CI banned-pattern guard (`tools/scripts/banned-patterns.sh`) | CI + `domain.input_validation` |
