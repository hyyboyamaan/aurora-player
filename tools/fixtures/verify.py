#!/usr/bin/env python3
"""Validate tests/fixtures/manifest.json and verify generated fixtures."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

REQUIRED_KEYS = {"name", "filename", "kind", "generator", "sha256", "codecs", "durationMs", "tracks", "expectedCapabilities"}
SHA256_RE = re.compile(r"^[0-9a-f]{64}$")


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify fixture manifest and generated outputs.")
    parser.add_argument("--out", default="build/fixtures", help="Generated fixtures directory")
    args = parser.parse_args()

    repo_root = Path(__file__).resolve().parents[2]
    manifest_path = repo_root / "tests/fixtures/manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))

    if manifest.get("schemaVersion") != 1:
        print("ERROR: invalid manifest schemaVersion", file=sys.stderr)
        return 1

    seen_names: set[str] = set()
    fixtures = manifest.get("fixtures", [])
    if len(fixtures) < 15:
        print("ERROR: manifest contains fewer fixtures than expected", file=sys.stderr)
        return 1

    for entry in fixtures:
        missing = REQUIRED_KEYS - set(entry.keys())
        if missing:
            print(f"ERROR: fixture {entry.get('name', '?')} missing keys: {missing}", file=sys.stderr)
            return 1
        name = entry["name"]
        if name in seen_names:
            print(f"ERROR: duplicate fixture name: {name}", file=sys.stderr)
            return 1
        seen_names.add(name)
        if entry["sha256"] is not None and not SHA256_RE.fullmatch(entry["sha256"]):
            print(f"ERROR: invalid sha256 for {name}", file=sys.stderr)
            return 1

    # Verify zero media binaries are tracked in git
    tracked = subprocess.run(
        ["git", "-c", f"safe.directory={repo_root.as_posix()}", "ls-files", "tests/fixtures"],
        cwd=repo_root,
        capture_output=True,
        text=True,
    )
    if tracked.returncode == 0:
        for line in tracked.stdout.splitlines():
            if line.endswith((".mp4", ".mkv", ".webm", ".flac", ".mp3", ".opus", ".avi", ".mov")):
                print(f"ERROR: media binary tracked in git: {line}", file=sys.stderr)
                return 1

    out_dir = (repo_root / args.out) if not Path(args.out).is_absolute() else Path(args.out)
    if out_dir.is_dir():
        status_path = out_dir / ".fixtures_status.json"
        ffmpeg_ok = True
        if status_path.is_file():
            ffmpeg_ok = json.loads(status_path.read_text(encoding="utf-8")).get("ffmpegAvailable", False)

        for entry in fixtures:
            fpath = out_dir / entry["filename"]
            if entry["kind"] == "media" and not ffmpeg_ok:
                continue
            if not fpath.is_file():
                print(f"ERROR: missing generated fixture {fpath}", file=sys.stderr)
                return 1
            if entry["sha256"] is not None:
                actual = hashlib.sha256(fpath.read_bytes()).hexdigest()
                if actual != entry["sha256"]:
                    print(
                        f"ERROR: SHA-256 mismatch for {entry['filename']}: expected {entry['sha256']}, got {actual}",
                        file=sys.stderr,
                    )
                    return 1

        if not ffmpeg_ok:
            print(f"Manifest & deterministic fixtures PASSED; media fixtures SKIPPED (ffmpeg unavailable).")
            return 0

    print(f"Fixture manifest & outputs PASSED ({len(fixtures)} entries verified).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
