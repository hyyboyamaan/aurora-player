# Manual Audio Device QA Matrix (Slice 081)

| Scenario | Platform | Expected Behavior | Status |
| --- | --- | --- | --- |
| USB DAC / 3.5mm hot-unplug while playing (`SwitchToDefault`) | Windows / Linux / macOS | Switches to default device with non-modal notice; no crash or hang | `BLOCKED` (manual hardware check) |
| Bluetooth headset disconnect while playing (`PausePlayback`) | Windows / Linux / macOS | Pauses playback and shows non-modal disconnect notice | `BLOCKED` (manual hardware check) |
| Device sample-rate change (44.1 kHz -> 48 kHz) | Windows / Linux | Output reinitializes cleanly without audio stutter or freeze | `BLOCKED` (manual hardware check) |
| No audio output devices connected | Windows / Linux / macOS | Video continues playing silently with non-modal notice | `BLOCKED` (manual hardware check) |
| Mocked device enumeration, persistence, fallback, unplug, exclusive gating | Automated (`ctest -R audio_devices`) | `app.audio_devices` passes | Automated |
