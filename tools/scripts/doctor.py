#!/usr/bin/env python3
"""Environment doctor script for Aurora Player contributors (Slice 147)."""

from __future__ import annotations

import shutil
import sys

REQUIRED = ("cmake", "ninja", "python3" if sys.platform != "win32" else "python")
RECOMMENDED = ("c++", "clang-format", "qmllint", "git")


def main() -> int:
    missing_req: list[str] = []
    for tool in REQUIRED:
        path = shutil.which(tool)
        if path:
            print(f"[OK]   {tool}: {path}")
        else:
            print(f"[FAIL] {tool}: not found in PATH")
            missing_req.append(tool)

    for tool in RECOMMENDED:
        path = shutil.which(tool)
        if path:
            print(f"[OK]   {tool}: {path}")
        else:
            print(f"[WARN] {tool}: not found in PATH")

    if missing_req:
        return 1
    print("Aurora environment doctor PASSED.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
