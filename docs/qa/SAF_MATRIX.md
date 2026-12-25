# Android SAF & Content-URI Provider Matrix (Slice 065)

- **Status**: `BLOCKED` on-device (unit tests for `SafUriValidator` pass; physical ARM64 device required for provider tests).

| Provider / Source | URI / Grant | Expected | Result |
|---|---|---|---|
| Local internal storage | `content://com.android.externalstorage.documents/...` | Plays via FD/SAF; persistable only if history enabled | `BLOCKED` |
| SD card | `content://com.android.externalstorage.documents/...` | Plays via FD/SAF | `BLOCKED` |
| Downloads | `content://com.android.providers.downloads.documents/...` | Plays via FD/SAF; display name/size/mime queried off UI thread | `BLOCKED` |
| Cloud provider (Drive/Nextcloud) | `content://...` | Timeout/cancel handled cleanly with clear message | `BLOCKED` |
| Revoked URI permission | Stale URI | Graceful error + re-pick prompt | `BLOCKED` |
