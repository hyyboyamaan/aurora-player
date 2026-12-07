#!/usr/bin/env python3
"""WCAG 2.1 contrast checker for Aurora Player design tokens (stdlib only)."""

from __future__ import annotations

import json
import sys
from pathlib import Path


def parse_hex_color(raw: str) -> tuple[float, float, float, float]:
    val = raw.strip()
    if not val.startswith("#"):
        raise ValueError(f"Expected #hex color, got {raw!r}")
    hex_part = val[1:]
    if len(hex_part) == 6:
        a = 255
        r = int(hex_part[0:2], 16)
        g = int(hex_part[2:4], 16)
        b = int(hex_part[4:6], 16)
    elif len(hex_part) == 8:
        a = int(hex_part[0:2], 16)
        r = int(hex_part[2:4], 16)
        g = int(hex_part[4:6], 16)
        b = int(hex_part[6:8], 16)
    else:
        raise ValueError(f"Unsupported hex length in {raw!r}")
    return (r / 255.0, g / 255.0, b / 255.0, a / 255.0)


def linearize(channel: float) -> float:
    if channel <= 0.04045:
        return channel / 12.92
    return ((channel + 0.055) / 1.055) ** 2.4


def relative_luminance(rgb: tuple[float, float, float]) -> float:
    r, g, b = rgb
    return 0.2126 * linearize(r) + 0.7152 * linearize(g) + 0.0722 * linearize(b)


def composite_over(fg: tuple[float, float, float, float], bg: tuple[float, float, float, float]) -> tuple[float, float, float]:
    alpha = fg[3]
    return (
        fg[0] * alpha + bg[0] * (1.0 - alpha),
        fg[1] * alpha + bg[1] * (1.0 - alpha),
        fg[2] * alpha + bg[2] * (1.0 - alpha),
    )


def contrast_ratio(fg_hex: str, bg_hex: str) -> float:
    fg = parse_hex_color(fg_hex)
    bg = parse_hex_color(bg_hex)
    bg_rgb = (bg[0], bg[1], bg[2])
    fg_rgb = composite_over(fg, bg) if fg[3] < 1.0 else (fg[0], fg[1], fg[2])
    l1 = relative_luminance(fg_rgb)
    l2 = relative_luminance(bg_rgb)
    hi = max(l1, l2)
    lo = min(l1, l2)
    return (hi + 0.05) / (lo + 0.05)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[2]
    tokens_path = repo_root / "src/ui/qml/theme/tokens.json"
    data = json.loads(tokens_path.read_text(encoding="utf-8"))

    themes: dict[str, dict[str, str]] = data["themes"]
    checks: list[dict[str, object]] = data["contrastChecks"]

    failures: list[str] = []
    checked = 0
    for theme_name, palette in themes.items():
        for entry in checks:
            fg_role = str(entry["fg"])
            bg_role = str(entry["bg"])
            kind = str(entry["kind"])
            min_ratio = 4.5 if kind == "text" else 3.0
            ratio = contrast_ratio(palette[fg_role], palette[bg_role])
            checked += 1
            if ratio < min_ratio:
                failures.append(
                    f"{theme_name}: {fg_role} ({palette[fg_role]}) on {bg_role} ({palette[bg_role]}) "
                    f"[{kind}] ratio={ratio:.2f}:1 < {min_ratio:.1f}:1"
                )

    if failures:
        print("WCAG contrast check FAILED:", file=sys.stderr)
        for f in failures:
            print(f"  {f}", file=sys.stderr)
        return 1

    print(f"Contrast check PASSED: {checked} pairs verified across {len(themes)} themes.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
