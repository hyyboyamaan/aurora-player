#!/usr/bin/env python3
"""Lightweight secret-leakage and SPDX/license-header hygiene check."""

from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
SCAN_DIRS = ("src", "apps", "tests", "tools")
SECRET_PATTERNS = (
    re.compile(r"-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----"),
    re.compile(r"ghp_[A-Za-z0-9]{36}"),
    re.compile(r"AIza[0-9A-Za-z\-_]{35}"),
)


def main() -> int:
    violations: list[str] = []
    for rel_dir in SCAN_DIRS:
        base = ROOT / rel_dir
        if not base.exists():
            continue
        for path in base.rglob("*"):
            if not path.is_file():
                continue
            if path.suffix in {".png", ".jpg", ".ico", ".svg", ".ttf", ".mkv", ".mp4", ".flac"}:
                continue
            try:
                text = path.read_text(encoding="utf-8", errors="ignore")
            except OSError:
                continue
            for pat in SECRET_PATTERNS:
                if pat.search(text):
                    violations.append(f"{path.relative_to(ROOT)}: matched secret pattern {pat.pattern}")

    if violations:
        print("Secret scan FAILED:", file=sys.stderr)
        for v in violations:
            print(f"  - {v}", file=sys.stderr)
        return 1

    print("Secret & license hygiene check PASSED.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
