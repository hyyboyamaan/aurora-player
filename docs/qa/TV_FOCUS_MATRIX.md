# Large-Screen / 10-Foot UI Test Matrix (`Slice 117`)

| Check | Resolution / Platform | Result | Notes |
| --- | --- | --- | --- |
| D-pad / Arrow-key traversal & focus memory | Headless unit (`ui.tv_focus`) | `PASS` | `TvFocusNavigator` verified across screens with zero focus traps |
| Overscan-safe margins (5%) | 1920x1080 (`96x54`), 3840x2160 (`192x108`) | `PASS` | Verified in `ui.tv_focus` & `TvPlayerShell.qml` |
| QML token & lint compliance | `qmllint` + `lint_qml_tokens` | `PASS` | Uses `Theme.*` tokens only |
| Physical TV / Android TV Leanback | 1080p / 4K HDMI TV | `BLOCKED` | Pending manual hardware verification; Android TV manifest/leanback banner documented as out-of-scope until TV APK target |
