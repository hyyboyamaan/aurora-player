# Android Picture-in-Picture (PiP) Matrix (Slice 070)

- **Status**: `BLOCKED` on-device (unit tests for `AndroidPipController` pass; physical ARM64 device required).

| Scenario | Expected Behavior | Result |
|---|---|---|
| Home gesture while playing video (API 26+) | Enters PiP with clamped aspect ratio (`1/2.39 .. 2.39`) and hides chrome | `BLOCKED` |
| Expand PiP back to app | Restores full UI chrome and continues playback | `BLOCKED` |
| Dismiss/close PiP window | `isFinishing=true` stops playback cleanly without orphaned audio | `BLOCKED` |
| Unsupported device / API < 26 | `pipAvailable=false`; PiP control hidden gracefully | `BLOCKED` |
