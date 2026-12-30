#!/usr/bin/env python3
"""Supply-chain license, pin, and CVE waiver gate (Slice 142)."""

from __future__ import annotations

import argparse
import datetime
import json
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
WAIVERS_PATH = ROOT / "tools" / "security" / "cve-waivers.json"
LICENSING_PATH = ROOT / "docs" / "LICENSING.md"


def check_waivers(today: datetime.date, injected_cve: str | None) -> list[str]:
    errors: list[str] = []
    data = json.loads(WAIVERS_PATH.read_text(encoding="utf-8"))
    waivers = data.get("waivers", [])
    active_ids: set[str] = set()

    for w in waivers:
        for req in ("id", "package", "owner", "rationale", "expires_on"):
            if not w.get(req):
                errors.append(f"Waiver missing required field '{req}': {w}")
        exp_str = w.get("expires_on", "")
        try:
            exp_date = datetime.date.fromisoformat(exp_str)
            if exp_date < today:
                errors.append(f"Expired CVE waiver {w.get('id')} (expired {exp_str})")
            else:
                active_ids.add(str(w.get("id")))
        except ValueError:
            errors.append(f"Invalid waiver date '{exp_str}' for {w.get('id')}")

    if injected_cve and injected_cve not in active_ids:
        errors.append(f"Unwaived vulnerability detected: {injected_cve}")

    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description="Aurora supply-chain gate")
    parser.add_argument("--test-injected-cve", action="store_true", help="Simulate unwaived CVE failure")
    args = parser.parse_args()

    pin_res = subprocess.run(
        [sys.executable, str(ROOT / "tools" / "scripts" / "check-pins.py")],
        cwd=ROOT,
        capture_output=True,
        text=True,
    )
    if pin_res.returncode != 0:
        print(pin_res.stdout, pin_res.stderr, file=sys.stderr)
        return 1

    if not LICENSING_PATH.exists() or "LGPL" not in LICENSING_PATH.read_text(encoding="utf-8"):
        print("ERROR: docs/LICENSING.md missing or incomplete", file=sys.stderr)
        return 1

    injected = "CVE-2099-00001-INJECTED-TEST" if args.test_injected_cve else None
    errs = check_waivers(datetime.date.today(), injected)
    if errs:
        for e in errs:
            print(f"SUPPLY_CHAIN_GATE_FAIL: {e}", file=sys.stderr)
        return 1

    print("Supply-chain license, pin, and waiver gate PASSED.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
