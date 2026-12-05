#!/usr/bin/env python3
"""Verify cmake/mpv-pins.json policy and optional downloaded archive SHA-256."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import sys
from pathlib import Path

SHA256_RE = re.compile(r"^[0-9a-f]{64}$")
FORBIDDEN_REFS = ("main", "master", "head", "latest", "nightly")


def verify_manifest(manifest_path: Path) -> list[str]:
    errors: list[str] = []
    data = json.loads(manifest_path.read_text(encoding="utf-8"))
    if data.get("schemaVersion") != 1:
        errors.append("mpv-pins.json: invalid schemaVersion")
    mpv_ver = str(data.get("mpvVersion", ""))
    if not mpv_ver or any(bad in mpv_ver.lower() for bad in FORBIDDEN_REFS):
        errors.append(f"mpv-pins.json: unpinned mpvVersion '{mpv_ver}'")
    for plat, cfg in data.get("platforms", {}).items():
        ver = str(cfg.get("version", ""))
        if not ver or any(bad in ver.lower() for bad in FORBIDDEN_REFS):
            errors.append(f"mpv-pins.json[{plat}]: unpinned version '{ver}'")
    return errors


def verify_archive_hash(archive_path: Path, expected_sha256: str) -> bool:
    if not SHA256_RE.fullmatch(expected_sha256.lower()):
        print(f"ERROR: expected hash is not a valid 64-char SHA-256: {expected_sha256}", file=sys.stderr)
        return False
    h = hashlib.sha256()
    with archive_path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    actual = h.hexdigest().lower()
    if actual != expected_sha256.lower():
        print(f"ERROR: SHA-256 mismatch: expected {expected_sha256}, got {actual}", file=sys.stderr)
        return False
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify libmpv pin manifest and archive hash.")
    parser.add_argument("--check-manifest", action="store_true", help="Validate cmake/mpv-pins.json")
    parser.add_argument("--archive", help="Path to downloaded libmpv archive")
    parser.add_argument("--platform", help="Platform key in cmake/mpv-pins.json")
    parser.add_argument("--self-test", action="store_true", help="Run internal self-test")
    args = parser.parse_args()

    repo_root = Path(__file__).resolve().parents[2]
    manifest_path = repo_root / "cmake/mpv-pins.json"

    if args.self_test:
        tmp = repo_root / "build/_mpv_hash_selftest.bin"
        tmp.parent.mkdir(parents=True, exist_ok=True)
        tmp.write_bytes(b"aurora-mpv-hash-check")
        expected = hashlib.sha256(b"aurora-mpv-hash-check").hexdigest()
        assert verify_archive_hash(tmp, expected)
        assert not verify_archive_hash(tmp, "0" * 64)
        tmp.unlink()
        print("verify-mpv-hash self-test: PASS")
        return 0

    errors = verify_manifest(manifest_path)
    if errors:
        for err in errors:
            print(f"ERROR: {err}", file=sys.stderr)
        return 1

    if args.archive:
        if not args.platform:
            print("ERROR: --platform is required with --archive", file=sys.stderr)
            return 1
        data = json.loads(manifest_path.read_text(encoding="utf-8"))
        plat_cfg = data.get("platforms", {}).get(args.platform)
        if not plat_cfg:
            print(f"ERROR: unknown platform '{args.platform}'", file=sys.stderr)
            return 1
        if not verify_archive_hash(Path(args.archive), plat_cfg["sha256"]):
            return 1
        print(f"Archive SHA-256 verified for {args.platform}.")
        return 0

    print("mpv-pins manifest check PASSED.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
