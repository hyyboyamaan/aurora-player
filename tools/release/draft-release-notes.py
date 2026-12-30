#!/usr/bin/env python3
"""Draft release notes from Conventional Commits since last tag (Slice 156)."""

from __future__ import annotations

import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]


def main() -> int:
    rev_range = sys.argv[1] if len(sys.argv) > 1 else "HEAD~20..HEAD"
    out = subprocess.check_output(
        ["git", "-c", f"safe.directory={ROOT.as_posix()}", "log", "--oneline", rev_range],
        cwd=ROOT,
        text=True,
    )
    feats, fixes, docs_ci = [], [], []
    for line in out.strip().splitlines():
        if " feat" in line:
            feats.append(f"- {line}")
        elif " fix" in line:
            fixes.append(f"- {line}")
        else:
            docs_ci.append(f"- {line}")

    print("# Aurora Player Release Notes (Draft)\n")
    print("## Features\n" + ("\n".join(feats) if feats else "- None"))
    print("\n## Fixes\n" + ("\n".join(fixes) if fixes else "- None"))
    print("\n## Security, Docs & Infrastructure\n" + ("\n".join(docs_ci) if docs_ci else "- None"))
    print("\n## Known Limitations\n- See docs/release/RC_GATE.md and docs/qa/A11Y_AUDIT_2.md.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
