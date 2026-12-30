#!/usr/bin/env python3
"""Generate docs/user/PLATFORM_SUPPORT.md from tools/release/platform-parity.json (Slice 161)."""

from __future__ import annotations

import json
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]


def main() -> int:
    data = json.loads((ROOT / "tools" / "release" / "platform-parity.json").read_text(encoding="utf-8"))
    lines = [
        "# Platform Support & Parity Matrix (Slice 161)",
        "",
        "Generated from `tools/release/platform-parity.json`.",
        "",
        "| Feature | Windows | macOS | Linux | Android | Gap Classification | Owner |",
        "|---|---|---|---|---|---|---|",
    ]
    for f in data["features"]:
        lines.append(
            f"| {f['feature']} | {f['windows']} | {f['macos']} | {f['linux']} | {f['android']} | `{f['gap_type']}` | `{f['owner']}` |"
        )
    out = ROOT / "docs" / "user" / "PLATFORM_SUPPORT.md"
    out.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Generated {out} ({len(data['features'])} features).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
