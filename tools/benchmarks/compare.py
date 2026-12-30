#!/usr/bin/env python3
"""Compare two Aurora benchmark JSON reports with noise threshold tolerance."""

from __future__ import annotations

import argparse
import json
import pathlib
import sys


def main() -> int:
    parser = argparse.ArgumentParser(description="Compare benchmark JSON reports")
    parser.add_argument("baseline", help="Baseline JSON path")
    parser.add_argument("candidate", help="Candidate JSON path")
    parser.add_argument("--threshold-pct", type=float, default=15.0, help="Allowed regression percentage")
    args = parser.parse_args()

    base = json.loads(pathlib.Path(args.baseline).read_text(encoding="utf-8"))
    cand = json.loads(pathlib.Path(args.candidate).read_text(encoding="utf-8"))

    base_map = {s["name"]: s for s in base.get("scenarios", [])}
    cand_map = {s["name"]: s for s in cand.get("scenarios", [])}

    regressions: list[str] = []
    for name, c in cand_map.items():
        if name not in base_map:
            continue
        b_med = float(base_map[name]["median_ms"])
        c_med = float(c["median_ms"])
        if b_med <= 0.0:
            continue
        delta_pct = ((c_med - b_med) / b_med) * 100.0
        print(f"{name}: baseline={b_med:.2f}ms candidate={c_med:.2f}ms delta={delta_pct:+.1f}%")
        if delta_pct > args.threshold_pct:
            regressions.append(f"{name} regressed by {delta_pct:.1f}% (> {args.threshold_pct:.1f}%)")

    if regressions:
        for r in regressions:
            print(f"REGRESSION: {r}", file=sys.stderr)
        return 1

    print("Benchmark comparison PASSED (within noise threshold).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
