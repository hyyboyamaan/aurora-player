# Release Signing & Notarization Strategy (Slice 152)

> [!IMPORTANT]
> **Secret-Free Repository Policy:** No signing keys, keystores, or certificates are ever committed to this repository or pasted into chat. Production signing steps in CI remain **BLOCKED** until maintainer signing secrets/OIDC credentials are configured in protected GitHub Environments.

## 1. Per-Platform Signing

| Platform | Mechanism | Verification Command | Status |
|---|---|---|---|
| **Windows** | Authenticode (Azure Trusted Signing / HSM) | `signtool verify /pa /all AuroraSetup.exe` | Strategy ready; cert pending |
| **macOS** | Developer ID Application + `notarytool` + `stapler` | `spctl --assess --type execute Aurora.app` | Strategy ready; Apple ID pending |
| **Linux** | Detached GPG signatures on AppImage / `.deb` / repo metadata | `gpg --verify Aurora.AppImage.asc Aurora.AppImage` | Strategy ready; release key pending |
| **Android** | Play App Signing / upload keystore (APK v2/v3) | `apksigner verify --verbose aurora.apk` | Debug keystore only (`Slice 062`) |

## 2. Key Custody, CI Policy & Incident Response

- **Custody:** Hardware-backed HSM / cloud KMS or offline air-gapped GPG primary key with offline backup.
- **CI Execution:** Signing jobs run **only** on tagged releases (`v*`) from `main` inside a protected GitHub Environment requiring maintainer approval.
- **Pre-Release Check:** `tools/scripts/check-secrets-spdx.py` ensures zero private keys exist in source or logs.
- **Leaked Key Incident Procedure:**
  1. Immediately revoke compromised certificate/GPG subkey and rotate CI environment secrets.
  2. Publish revocation notice and issue a re-signed patch release.
  3. Audit all releases signed after the suspected compromise window.
