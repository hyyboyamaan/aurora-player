# Android Lifecycle & Touch Shell Checklist (Slice 064)

- **Device Tested**: Samsung `SM-E156B` (Android 16 / API 36, `arm64-v8a`) on `2026-12-25`.
- **Unit Tests**: `platform.android_lifecycle` passed (`65/65` CTest).

| Scenario | Expected Behavior | Result |
|---|---|---|
| Background (`onPause` -> `onStop`) | Video pauses by default; position persisted on `onStop`; engine not recreated | `MET` (15 BG/FG cycles; PID `29006` preserved, zero crashes) |
| Foreground (`onResume`) | Resumes only if paused by lifecycle; immersive system bars restored | `MET` (15 BG/FG cycles; zero crashes) |
| Rotate during playback | `configChanges` handled without recreating engine; insets updated | `MET` (16 rotation cycles; PID `29006` preserved, zero crashes) |
| Split-screen & display cutout | `SHORT_EDGES` cutout + inset padding; controls stay reachable | `PENDING` (manual visual check) |
| TalkBack smoke check | Core transport/overlay controls announce labels and remain operable | `BLOCKED` (manual TalkBack run) |
