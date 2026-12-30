#!/usr/bin/env python3
"""Reproducible Aurora Player benchmark harness (measurements, not marketing)."""

from __future__ import annotations

import argparse
import json
import math
import os
import pathlib
import platform
import statistics
import subprocess
import time
from datetime import datetime, timezone

ROOT = pathlib.Path(__file__).resolve().parents[2]


def percentile(sorted_vals: list[float], pct: float) -> float:
    if not sorted_vals:
        return 0.0
    idx = (len(sorted_vals) - 1) * (pct / 100.0)
    lo = math.floor(idx)
    hi = math.ceil(idx)
    if lo == hi:
        return sorted_vals[lo]
    return sorted_vals[lo] + (sorted_vals[hi] - sorted_vals[lo]) * (idx - lo)


def git_commit() -> str:
    try:
        out = subprocess.check_output(
            ["git", "-c", f"safe.directory={ROOT.as_posix()}", "rev-parse", "--short", "HEAD"],
            cwd=ROOT,
            text=True,
            stderr=subprocess.DEVNULL,
        )
        return out.strip()
    except Exception:
        return "unknown"


def capture_metadata(build_type: str) -> dict[str, object]:
    return {
        "banner": "measurements, not marketing",
        "timestamp_utc": datetime.now(timezone.utc).isoformat(),
        "commit": git_commit(),
        "os": platform.platform(),
        "machine": platform.machine(),
        "processor": platform.processor(),
        "cpu_count": os.cpu_count() or 1,
        "python_version": platform.python_version(),
        "build_type": build_type,
        "settings_profile": "default-offline",
    }


def run_micro_scenario(name: str, fn, warmup: int, reps: int) -> dict[str, object]:
    for _ in range(warmup):
        fn()
    samples_ms: list[float] = []
    for _ in range(reps):
        t0 = time.perf_counter()
        fn()
        t1 = time.perf_counter()
        samples_ms.append((t1 - t0) * 1000.0)

    ordered = sorted(samples_ms)
    med = statistics.median(ordered)
    stdev = statistics.stdev(ordered) if len(ordered) > 1 else 0.0
    outliers = [x for x in ordered if med > 0 and x > med * 2.5]
    return {
        "name": name,
        "repetitions": reps,
        "median_ms": round(med, 4),
        "p95_ms": round(percentile(ordered, 95.0), 4),
        "p99_ms": round(percentile(ordered, 99.0), 4),
        "stddev_ms": round(stdev, 4),
        "outlier_count": len(outliers),
    }


def run_ctest_scenario(name: str, regex: str, build_dir: pathlib.Path, warmup: int, reps: int) -> dict[str, object]:
    def _invoke() -> None:
        subprocess.run(
            ["ctest", "--test-dir", str(build_dir), "-R", regex, "--output-on-failure"],
            cwd=ROOT,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            check=True,
        )

    return run_micro_scenario(name, _invoke, warmup, reps)


def main() -> int:
    parser = argparse.ArgumentParser(description="Aurora Player benchmark harness")
    parser.add_argument("--all", action="store_true", help="Run all scenarios")
    parser.add_argument("--ui", action="store_true", help="Run UI benchmark scenarios")
    parser.add_argument("--playback", action="store_true", help="Run playback benchmark scenarios")
    parser.add_argument("--build-dir", default="build/dev-debug", help="Build directory")
    parser.add_argument("--warmup", type=int, default=1, help="Warm-up iterations")
    parser.add_argument("--reps", type=int, default=3, help="Measured repetitions")
    parser.add_argument("--out", default="build/bench/report.json", help="Output JSON path")
    parser.add_argument("--md", default="build/bench/report.md", help="Output Markdown path")
    args = parser.parse_args()

    run_all = args.all or (not args.ui and not args.playback)
    build_dir = ROOT / args.build_dir
    scenarios: list[dict[str, object]] = []

    if run_all or args.ui:
        if build_dir.exists():
            scenarios.append(
                run_ctest_scenario("ui_shell_and_layout", r"^ui\.(shell_smoke|player_layout)$", build_dir, args.warmup, args.reps)
            )
        else:
            scenarios.append(
                run_micro_scenario("ui_token_parse_fallback", lambda: json.loads('{"spacingMd":12}'), args.warmup, args.reps)
            )

    if run_all or args.playback:
        if build_dir.exists():
            scenarios.append(
                run_ctest_scenario("playback_seek_and_open", r"^app\.(seek|playback_transport)$", build_dir, args.warmup, args.reps)
            )
        else:
            scenarios.append(
                run_micro_scenario("playback_model_fallback", lambda: sum(range(1000)), args.warmup, args.reps)
            )

    if run_all:
        if build_dir.exists():
            scenarios.append(
                run_ctest_scenario("library_scan_and_search", r"^catalog\.(scanner|library_search)$", build_dir, args.warmup, args.reps)
            )

    report = {
        "metadata": capture_metadata(build_dir.name),
        "scenarios": scenarios,
    }

    out_path = ROOT / args.out
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")

    md_lines = [
        "# Aurora Benchmark Report",
        "",
        "> **Banner:** measurements, not marketing",
        "",
        f"- **Commit:** `{report['metadata']['commit']}`",
        f"- **OS / Machine:** `{report['metadata']['os']}` (`{report['metadata']['machine']}`)",
        f"- **CPU Count:** `{report['metadata']['cpu_count']}`",
        f"- **Build Dir:** `{args.build_dir}`",
        "",
        "| Scenario | Reps | Median (ms) | p95 (ms) | p99 (ms) | StdDev (ms) | Outliers |",
        "|---|---:|---:|---:|---:|---:|---:|",
    ]
    for s in scenarios:
        md_lines.append(
            f"| `{s['name']}` | {s['repetitions']} | {s['median_ms']} | {s['p95_ms']} | {s['p99_ms']} | {s['stddev_ms']} | {s['outlier_count']} |"
        )
    md_path = ROOT / args.md
    md_path.parent.mkdir(parents=True, exist_ok=True)
    md_path.write_text("\n".join(md_lines) + "\n", encoding="utf-8")

    print(f"Benchmark report written to {out_path} and {md_path} ({len(scenarios)} scenarios).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
