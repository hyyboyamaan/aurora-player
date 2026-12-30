# Streaming Protocols Architecture & Compatibility (`Slice 112`)

## Protocol Allow-List (`protocol_whitelist`)

Aurora Player delegates all streaming protocol handling to `libmpv` / `FFmpeg` with an explicit `protocol_whitelist` to reduce attack surface:

| Protocol | Default State | Windows (`mpv 0.42`) | Linux CI (`mpv`) | Notes |
| --- | --- | --- | --- | --- |
| `http` / `https` | Opt-in per session | Supported | Supported | Slice 108 baseline |
| `HLS` (`m3u8`) | Enabled with `http`/`https` | Supported | Supported | Live streams (`!#EXT-X-ENDLIST`) disable seekbar duration & show `Live` badge |
| `DASH` (`mpd`) | Enabled with `http`/`https` | Supported (if `libxml2` built) | Varies by distro FFmpeg | Clear-key / unencrypted only; **DRM unsupported** |
| `RTSP` | **OFF by default** | Supported | Supported | Requires explicit opt-in confirmation; adds `rtsp,rtp,udp` to whitelist |
| `RTMP` / `SRT` | **Disabled** | Not allow-listed | Not allow-listed | Excluded from `protocol_whitelist` |

## Known Limitations

- **DRM**: Widevine/PlayReady/FairPlay encrypted streams are **unsupported**.
- **Live Streams**: Unknown duration hides seekbar scrubbing and surfaces a `Live` indicator.
