# Release-Candidate Quality Gate (Slice 155)

## 1. Automated Gate Criteria (`tools/release/rc-gate.py`)

Promotion from `main` to a Release Candidate requires:
1. All platform CI jobs green (`build-and-test`, `asan`, `tsan`, `policy-and-format`).
2. `tools/license-audit/verify-artifacts.sh` (SBOM + `THIRD_PARTY_NOTICES.md` + `supply-chain-gate.py`).
3. `tools/scripts/check-docs.py`, `check-translations.py`, `check-hardcoded-strings.py`.
4. Threat model reviewed (`docs/security/THREAT_MODEL.md`), UI & A11y audits complete (`docs/qa/UI_REVIEW.md`, `docs/qa/A11Y_AUDIT_2.md`), and performance baselines recorded (`docs/perf/`).

## 2. Severity Policy

- **Automatic Blocker:** Any open Critical/High defect, crash-on-launch, data-loss bug, or unwaived CVE/license violation blocks release promotion.
- **Waivers:** Require named owner, rationale, and expiry date (`tools/security/cve-waivers.json`).

## 3. Manual Sign-Off Block (Attached per RC)

- QA Lead: `______________________` Date: `__________`
- Security Lead: `______________________` Date: `__________`
- License / Legal Review: `______________________` Date: `__________`
- Release Manager: `______________________` Date: `__________`
