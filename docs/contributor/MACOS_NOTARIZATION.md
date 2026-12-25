# macOS Notarization Plan (Deferred Execution to Slice 152)

1. Sign nested frameworks/dylibs (`libmpv`, `FFmpeg`, Qt frameworks) with Developer ID Application and `--options runtime` + `packaging/macos/Aurora.entitlements`.
2. Sign `Aurora.app` (`codesign --deep` avoided; sign inside-out).
3. Submit `.zip`/`.dmg` to Apple Notary service via `xcrun notarytool submit --wait` and staple via `xcrun stapler staple`.
4. Verify with `spctl --assess --type execute --verbose Aurora.app`.
