# Now Playing Sample Plugin

This directory contains a minimal, least-privilege sample plugin manifest for Aurora Player's sandboxed plugin architecture (Slices 118–123).

## Capabilities Requested

- `playback.read_state`: Observes playback state transitions (`Playing`, `Paused`, `Stopped`).
- `ui.now_playing_badge`: Renders a `"Plugin: Now Playing Sample | ..."` attributed status badge.

## Fresh-Checkout Verification Walkthrough

1. Build the project and run the plugin verification suite:
   ```powershell
   cmake --preset dev-debug
   cmake --build build/dev-debug --target aurora_core_tests
   ctest --preset dev-debug -R "^(plugins\.|ui\.plugin_ui$)" --output-on-failure
   ```
2. Verify that `manifest.json` parses cleanly via `parsePluginManifest` and passes `validatePluginManifest` with `apiVersion = 1` and allow-listed capabilities.
3. Confirm plugins remain disabled by default (`pluginsEnabled == false`) until explicitly enabled by the user.
