#!/usr/bin/env python3
"""Release-candidate quality gate checker (Slice 155)."""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
REQUIRED_DOCS = (
    "docs/security/THREAT_MODEL.md",
    "docs/qa/UI_REVIEW.md",
    "docs/qa/A11Y_AUDIT_2.md",
    "docs/qa/INSTALL_MATRIX.md",
    "docs/release/REPRODUCIBILITY.md",
    "docs/release/SIGNING.md",
    "THIRD_PARTY_NOTICES.md",
)


def main() -> int:
    parser = argparse.ArgumentParser(description="Aurora RC quality gate")
    parser.add_argument("--test-injected-failure", action="store_true", help="Simulate failing gate")
    args = parser.parse_args()

    if args.test_injected_failure:
        print("RC_GATE_FAIL: Injected critical blocker prevents promotion.", file=sys.stderr)
        return 1

    for rel in REQUIRED_DOCS:
        if not (ROOT / rel).is_file():
            print(f"RC_GATE_FAIL: Missing required RC artifact '{rel}'", file=sys.stderr)
            return 1

    for script in (
        ["tools/scripts/supply-chain-gate.py"],
        ["tools/scripts/check-docs.py"],
        ["tools/scripts/check-translations.py"],
        ["tools/scripts/check-hardcoded-strings.py"],
    ):
        res = subprocess.run([sys.executable, str(ROOT / script[0])], cwd=ROOT)
        if res.returncode != 0:
            return res.returncode

    print("RC quality gate PASSED.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
