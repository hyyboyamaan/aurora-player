#!/usr/bin/env python3
"""Lint QML files outside src/ui/qml/theme/ for raw visual literals instead of Theme tokens."""

from __future__ import annotations

import re
import sys
from pathlib import Path

# Documented allow-list:
# - Literal 0 is allowed for collapsed spacing/margins/radii.
# - "transparent" is allowed for clear overlays.
# - Theme.* and Qt.* expressions are allowed.
HEX_COLOR_RE = re.compile(r"#[0-9A-Fa-f]{3,8}\b")
NAMED_COLOR_QUOTED_RE = re.compile(r"\b(?:color|border\.color)\s*:\s*[\"']([A-Za-z]+)[\"']")
NAMED_COLOR_BARE_RE = re.compile(r"\b(?:color|border\.color)\s*:\s*([A-Za-z]+)\s*(?:$|//|;)")
FONT_PIXEL_SIZE_RE = re.compile(r"\bfont\.pixelSize\s*:\s*(\d+)\b")
LAYOUT_LITERAL_RE = re.compile(
    r"\b(?:spacing|radius|margins|leftMargin|rightMargin|topMargin|bottomMargin)\s*:\s*(\d+)\b"
)

ALLOWED_NAMED_COLORS = {"transparent"}


def main() -> int:
    repo_root = Path(__file__).resolve().parents[2]
    qml_root = repo_root / "src/ui/qml"
    theme_root = (qml_root / "theme").resolve()

    violations: list[str] = []
    scanned = 0

    for qml_file in sorted(qml_root.rglob("*.qml")):
        if theme_root in qml_file.resolve().parents:
            continue
        scanned += 1
        rel = qml_file.relative_to(repo_root).as_posix()
        for lineno, line in enumerate(qml_file.read_text(encoding="utf-8", errors="replace").splitlines(), start=1):
            stripped = line.strip()
            if stripped.startswith("//"):
                continue

            if HEX_COLOR_RE.search(line):
                violations.append(f"{rel}:{lineno}: [raw-hex-color] {stripped}")

            for pattern in (NAMED_COLOR_QUOTED_RE, NAMED_COLOR_BARE_RE):
                for m in pattern.finditer(line):
                    val = m.group(1)
                    if val in ALLOWED_NAMED_COLORS:
                        continue
                    violations.append(f"{rel}:{lineno}: [raw-named-color] {stripped}")

            if FONT_PIXEL_SIZE_RE.search(line):
                violations.append(f"{rel}:{lineno}: [raw-font-pixelSize] {stripped}")

            for m in LAYOUT_LITERAL_RE.finditer(line):
                if m.group(1) != "0":
                    violations.append(f"{rel}:{lineno}: [raw-spacing-or-radius] {stripped}")

    if violations:
        print("QML design-token lint FAILED:", file=sys.stderr)
        for v in violations:
            print(f"  {v}", file=sys.stderr)
        return 1

    print(f"QML token lint PASSED: {scanned} QML files verified with zero raw visual literals.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
