#!/usr/bin/env python3
"""Verify internal markdown links in docs/user and docs/contributor (Slice 146)."""

from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
LINK_RE = re.compile(r"\[[^\]]+\]\(([^)#]+)(?:#[^)]+)?\)")


def main() -> int:
    errors: list[str] = []
    checked = 0
    for rel in ("docs/user", "docs/contributor"):
        base = ROOT / rel
        if not base.exists():
            continue
        for md in sorted(base.glob("*.md")):
            text = md.read_text(encoding="utf-8")
            for m in LINK_RE.finditer(text):
                target = m.group(1).strip()
                if not target or target.startswith(("http://", "https://", "mailto:")):
                    continue
                resolved = (md.parent / target).resolve()
                checked += 1
                if not resolved.exists():
                    errors.append(f"{md.relative_to(ROOT)} -> broken link '{target}'")

    if errors:
        for e in errors:
            print(f"DOCS_LINK_FAIL: {e}", file=sys.stderr)
        return 1

    print(f"Docs link check PASSED ({checked} links verified).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
