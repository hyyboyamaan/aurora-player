#!/usr/bin/env python3
"""Check QML files for un-wrapped user-visible text literals (Slice 143)."""

from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
QML_DIR = ROOT / "src" / "ui" / "qml"
TEXT_PROP_RE = re.compile(r'\b(?:text|title|message|confirmText|cancelText|accessibleName)\s*:\s*"([^"]+)"')
ALLOWLIST = {"", " "}


def main() -> int:
    violations: list[str] = []
    if QML_DIR.exists():
        for qml in sorted(QML_DIR.rglob("*.qml")):
            for lineno, line in enumerate(qml.read_text(encoding="utf-8").splitlines(), 1):
                if "qsTr(" in line or "qsTranslate(" in line:
                    continue
                m = TEXT_PROP_RE.search(line)
                if m and m.group(1) not in ALLOWLIST:
                    violations.append(f"{qml.relative_to(ROOT)}:{lineno}: literal '{m.group(1)}' not wrapped in qsTr()")

    if violations:
        print("Hardcoded string check FAILED:", file=sys.stderr)
        for v in violations:
            print(f"  - {v}", file=sys.stderr)
        return 1

    print("Hardcoded string check PASSED (all QML user-facing literals wrapped in qsTr).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
