# Android Lifecycle & Touch Shell Checklist (Slice 064)

- **Status**: `BLOCKED` on-device (unit tests for `AndroidLifecycleMapper` pass; physical ARM64 device required for lifecycle/TalkBack checks).

| Scenario | Expected Behavior | Result |
|---|---|---|
| Background (`onPause` -> `onStop`) | Video pauses by default; position persisted on `onStop`; engine not recreated | `BLOCKED` |
| Foreground (`onResume`) | Resumes only if paused by lifecycle; immersive system bars restored | `BLOCKED` |
| Rotate during playback | `configChanges` handled without recreating engine; insets updated | `BLOCKED` |
| Split-screen & display cutout | `SHORT_EDGES` cutout + inset padding; controls stay reachable | `BLOCKED` |
| TalkBack smoke check | Core transport/overlay controls announce labels and remain operable | `BLOCKED` |
