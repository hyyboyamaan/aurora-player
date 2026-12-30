# Supply-Chain Vulnerability & License Gate (Slice 142)

## 1. Automated Gate (`tools/scripts/supply-chain-gate.py`)

Runs locally (`ctest -R policy.supply_chain_gate`) and in CI:
1. **Pinning Check**: Invokes `tools/scripts/check-pins.py` and `verify-action-pins.py` to fail on any unpinned dependency or GitHub Action.
2. **SPDX License & Inventory Check**: Verifies `docs/LICENSING.md` audit table entries carry pinned versions and approved SPDX license identifiers (`LGPL-2.1-or-later`, `MIT`, `BSD-3-Clause`, `BSL-1.0`, `MPL-2.0`, `Apache-2.0`, `Public-Domain`, `GPL-2.0-or-later`).
3. **Waiver Expiry Check (`tools/security/cve-waivers.json`)**: Every active CVE waiver must include `id`, `package`, `owner`, `rationale`, and `expires_on` (`YYYY-MM-DD`); expired waivers fail the gate immediately.
4. **Negative Verification**: `python tools/scripts/supply-chain-gate.py --test-injected-cve` simulates an unwaived high/critical CVE and verifies non-zero exit.

## 2. Emergency CVE Update Procedure

For Critical/High CVEs in `libmpv`, `FFmpeg`, `Qt`, `SQLite`, or codec libraries:
1. Triage within `48 hours` of advisory publication.
2. Bump pinned version and SHA-256 manifest (`tools/scripts/verify-mpv-hash.py` / `build-linux-deps.sh` / `ci.yml`).
3. Run full `ctest`, `asan`, and `tsan` gates and cut a patch release within `7 days`.
