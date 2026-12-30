#!/usr/bin/env python3
"""Generate CycloneDX SBOM and THIRD_PARTY_NOTICES.md from pinned inventory (Slice 150)."""

from __future__ import annotations

import json
import pathlib
from datetime import datetime, timezone

ROOT = pathlib.Path(__file__).resolve().parents[2]

COMPONENTS = [
    {"name": "qt6", "version": "6.12.1", "license": "LGPL-3.0-only", "copyright": "The Qt Company Ltd."},
    {"name": "libmpv", "version": "0.42.0", "license": "LGPL-2.1-or-later", "copyright": "mpv contributors"},
    {"name": "ffmpeg", "version": "7.x", "license": "LGPL-2.1-or-later", "copyright": "FFmpeg developers"},
    {"name": "libplacebo", "version": "7.387.0", "license": "LGPL-2.1-or-later", "copyright": "libplacebo contributors"},
    {"name": "sqlite3", "version": "3.46+", "license": "Public-Domain", "copyright": "SQLite Consortium"},
    {"name": "catch2", "version": "3.7.1", "license": "BSL-1.0", "copyright": "Catch2 contributors (test-only)"},
]


def main() -> int:
    sbom_dir = ROOT / "build" / "release"
    sbom_dir.mkdir(parents=True, exist_ok=True)
    sbom = {
        "bomFormat": "CycloneDX",
        "specVersion": "1.5",
        "version": 1,
        "metadata": {
            "timestamp": datetime.now(timezone.utc).isoformat(),
            "component": {"name": "aurora-player", "type": "application"},
        },
        "components": [
            {
                "type": "library",
                "name": c["name"],
                "version": c["version"],
                "licenses": [{"license": {"id": c["license"]}}],
            }
            for c in COMPONENTS
        ],
    }
    (sbom_dir / "aurora-sbom.cdx.json").write_text(json.dumps(sbom, indent=2) + "\n", encoding="utf-8")

    notices = [
        "# Third-Party Notices",
        "",
        "Aurora Player ships with or links against the following third-party components.",
        "Corresponding source offers for LGPL/GPL components are provided alongside each release artifact.",
        "",
    ]
    for c in COMPONENTS:
        notices.append(f"- **{c['name']}** (`{c['version']}`) — License: `{c['license']}` — Copyright: {c['copyright']}")
    (ROOT / "THIRD_PARTY_NOTICES.md").write_text("\n".join(notices) + "\n", encoding="utf-8")
    print(f"Generated SBOM and THIRD_PARTY_NOTICES.md ({len(COMPONENTS)} components).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
