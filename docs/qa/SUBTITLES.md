# Subtitle Styling & Placement QA (`Slice 106`)

## Presets & Accessibility Defaults

| Preset | Font Size | Text / Outline | Background Opacity | Notes |
| --- | --- | --- | --- | --- |
| `Default` | `44` | `#FFFFFF` / `#000000` (`2.5`) | `0.35` | High-legibility sans-serif default |
| `HighContrast` | `48` | `#FFFF00` / `#000000` (`4.0`) | `0.80` | Maximum contrast box for low-vision |
| `LargeText` | `64` | `#FFFFFF` / `#000000` (`3.5`) | `0.50` | Enlarged text for distance viewing |

## ASS/SSA Override Policy

- **Default (`overrideAssStyles = false`)**: `sub-ass-override=no` preserves styled ASS/SSA typesetting, positioning, and karaoke.
- **Override (`overrideAssStyles = true`)**: `sub-ass-override=force` enforces user accessibility font/size/color over embedded ASS styles.

## Verification Matrix

| Format | Fixture | Verification | Notes |
| --- | --- | --- | --- |
| `SRT` | `subtitles_utf8.srt` | Automated (`playback.sub_style`) + `mpv` | Dynamic margin & preset properties validated |
| `ASS` | `subtitles_styled.ass` | Automated (`playback.sub_style`) | `sub-ass-override` toggle (`no` / `force`) validated |
| `VTT` | `subtitles.vtt` | Automated (`playback.sub_style`) | Dynamic margin composition validated |
| Visual screenshots | Desktop UI | `BLOCKED` | Pending interactive desktop session capture |
