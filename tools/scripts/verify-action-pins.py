#!/usr/bin/env python3
"""Verify every GitHub Actions `uses:` pin in .github/workflows/*.yml resolves."""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

USES_RE = re.compile(
    r"uses:\s*([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)@([0-9a-f]{40})\s*#\s*(v[0-9A-Za-z_.-]+)"
)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[2]
    workflows = sorted((repo_root / ".github" / "workflows").glob("*.yml"))
    if not workflows:
        print("ERROR: No workflow files found.", file=sys.stderr)
        return 1

    failures = 0
    checked = 0
    for wf in workflows:
        for lineno, line in enumerate(wf.read_text(encoding="utf-8").splitlines(), start=1):
            if "uses:" not in line:
                continue
            m = USES_RE.search(line)
            if not m:
                print(
                    f"ERROR: {wf.name}:{lineno}: `uses:` must be pinned to a 40-hex SHA with `# vX.Y.Z` comment: {line.strip()}",
                    file=sys.stderr,
                )
                failures += 1
                continue

            action, sha, tag = m.group(1), m.group(2), m.group(3)
            url = f"https://github.com/{action}.git"
            proc = subprocess.run(
                ["git", "ls-remote", "--tags", url, f"refs/tags/{tag}", f"refs/tags/{tag}^{{}}"],
                capture_output=True,
                text=True,
                timeout=20,
            )
            if proc.returncode != 0:
                print(f"ERROR: {wf.name}:{lineno}: git ls-remote failed for {action}: {proc.stderr.strip()}", file=sys.stderr)
                failures += 1
                continue

            shas = [parts.split()[0] for parts in proc.stdout.strip().splitlines() if parts.strip()]
            if sha not in shas:
                print(
                    f"ERROR: {wf.name}:{lineno}: {action}@{sha} does NOT match {tag} (resolved: {shas})",
                    file=sys.stderr,
                )
                failures += 1
            else:
                print(f"OK: {action}@{sha} ({tag})")
            checked += 1

    if checked == 0 or failures > 0:
        return 1
    print(f"All {checked} GitHub Action pins verified.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
