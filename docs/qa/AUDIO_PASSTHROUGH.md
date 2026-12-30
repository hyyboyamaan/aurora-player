# Audio Passthrough Hardware Checklist (Slice 165)

- **Status:** **BLOCKED** pending physical AV receiver / HDMI eARC hardware verification.
- **mpv 0.42 Options Verified:** `--audio-channels`, `--audio-normalize-downmix`, `--audio-spdif`.

## Manual Hardware Tests

| Test | Expected Behavior | Result |
|---|---|---|
| AC3 / E-AC3 bitstream over HDMI | Receiver displays Dolby Digital / DD+ | Pending hardware |
| DTS / TrueHD bitstream | Receiver locks bitstream; software volume bypassed | Pending hardware |
| Unsupported device fallback | Automatic fallback to decoded PCM + non-modal notice | Covered by fault-injection (`playback.audio_output`) |
