# Accessibility in Aurora Player (Slice 149)

## Supported Features

- **Keyboard-Only Navigation:** Full shortcut support ([SHORTCUTS.md](SHORTCUTS.md)), `Tab` focus into player overlay controls, and `Esc` to exit fullscreen or dismiss dialogs.
- **High-Contrast & Reduced Motion:** Light, Dark, and High-Contrast themes (`Theme.cpp`), plus automatic OS reduced-motion detection and manual override (`0 ms` animations).
- **Subtitles & Audio Descriptions:** Subtitle delay (`Z`/`X`), scale/font styling, and audio-track cycling (`A`) for descriptive audio tracks.
- **TV / 10-Foot Mode:** Directional D-pad focus navigation (`TvPlayerShell`).

## Known Gaps (Honest Disclosure)

- Live screen-reader verification across NVDA/Narrator, VoiceOver, Orca, and TalkBack is tracked as a manual release QA pass in [A11Y_AUDIT_2.md](../qa/A11Y_AUDIT_2.md).
- Formal external WCAG conformance certification is out of scope.
