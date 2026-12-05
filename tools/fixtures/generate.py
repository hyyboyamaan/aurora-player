#!/usr/bin/env python3
"""Deterministic synthetic test-fixture generator (never commits to source tree)."""

from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import subprocess
import sys
from pathlib import Path

SUBTITLE_PAYLOADS: dict[str, bytes] = {
    "sample_utf8.srt": (
        "1\n00:00:00,000 --> 00:00:01,000\nAurora synthetic UTF-8 line 日本語\n\n"
        "2\n00:00:01,000 --> 00:00:02,000\nSecond line\n"
    ).encode("utf-8"),
    "sample_utf16.srt": (
        "1\r\n00:00:00,000 --> 00:00:01,000\r\nAurora UTF-16 subtitle\r\n"
    ).encode("utf-16"),
    "sample_styled.ass": (
        "[Script Info]\nTitle: Synthetic ASS\nScriptType: v4.00+\n\n"
        "[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, "
        "OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, "
        "Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n"
        "Style: Default,Sans,24,&H00FFFFFF,&H000000FF,&H00000000,&H64000000,0,0,0,0,100,100,0,0,1,2,0,2,10,10,10,1\n\n"
        "[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
        "Dialogue: 0,0:00:00.00,0:00:02.00,Default,,0,0,0,,{\\b1}Aurora Styled ASS{\\b0}\n"
    ).encode("utf-8"),
    "sample.vtt": (
        "WEBVTT\n\n00:00:00.000 --> 00:00:02.000\nAurora synthetic WebVTT\n"
    ).encode("utf-8"),
    "malformed.srt": b"NOT_A_VALID_INDEX\n99:99:99,999 --> INVALID\n\xff\xfe\n",
}

CORRUPT_PAYLOADS: dict[str, bytes] = {
    "zero_duration_corrupt.mp4": b"\x00\x00\x00\x00NOT_FTYP_CORRUPT_HEADER",
    "truncated.mp4": b"\x00\x00\x00\x18ftypisom\x00\x00\x02\x00",
}

CHAPTERS_FFMETA = (
    ";FFMETADATA1\n"
    "[CHAPTER]\nTIMEBASE=1/1000\nSTART=0\nEND=2000\ntitle=Intro\n"
    "[CHAPTER]\nTIMEBASE=1/1000\nSTART=2000\nEND=4000\ntitle=Part Two\n"
)


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate synthetic media/subtitle fixtures.")
    parser.add_argument("--out", required=True, help="Output directory (e.g., build/fixtures)")
    parser.add_argument("--require-ffmpeg", action="store_true", help="Fail if ffmpeg is missing")
    args = parser.parse_args()

    repo_root = Path(__file__).resolve().parents[2]
    out_dir = Path(args.out).resolve()
    tests_dir = (repo_root / "tests").resolve()
    src_dir = (repo_root / "src").resolve()
    if out_dir == tests_dir or tests_dir in out_dir.parents or out_dir == src_dir or src_dir in out_dir.parents:
        print("ERROR: Refusing to generate fixtures inside tests/ or src/ source tree.", file=sys.stderr)
        return 1

    out_dir.mkdir(parents=True, exist_ok=True)

    for fname, payload in {**SUBTITLE_PAYLOADS, **CORRUPT_PAYLOADS}.items():
        (out_dir / fname).write_bytes(payload)

    (out_dir / "chapters.ffmeta").write_text(CHAPTERS_FFMETA, encoding="utf-8")

    manifest_path = repo_root / "tests/fixtures/manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))

    ffmpeg = shutil.which("ffmpeg")
    generated_media: list[str] = []
    skipped_media: list[str] = []

    if not ffmpeg:
        for entry in manifest["fixtures"]:
            if entry["kind"] == "media":
                skipped_media.append(entry["filename"])
        status = {
            "ffmpegAvailable": False,
            "generatedMedia": [],
            "skippedMedia": skipped_media,
        }
        (out_dir / ".fixtures_status.json").write_text(json.dumps(status, indent=2), encoding="utf-8")
        print(
            f"SKIP: ffmpeg not found; generated {len(SUBTITLE_PAYLOADS) + len(CORRUPT_PAYLOADS)} "
            f"deterministic subtitle/corrupt fixtures, skipped {len(skipped_media)} media fixtures."
        )
        return 1 if args.require_ffmpeg else 0

    for entry in manifest["fixtures"]:
        if entry["kind"] != "media":
            continue
        cmd_parts = entry["generator"].split()
        cmd_parts[0] = ffmpeg
        cmd_parts.append(str(out_dir / entry["filename"]))
        proc = subprocess.run(cmd_parts, cwd=out_dir, capture_output=True, text=True)
        if proc.returncode != 0:
            print(f"ERROR generating {entry['filename']}: {proc.stderr}", file=sys.stderr)
            return 1
        generated_media.append(entry["filename"])

    status = {
        "ffmpegAvailable": True,
        "generatedMedia": generated_media,
        "skippedMedia": [],
    }
    (out_dir / ".fixtures_status.json").write_text(json.dumps(status, indent=2), encoding="utf-8")
    print(f"Generated all {len(generated_media)} media fixtures and {len(SUBTITLE_PAYLOADS) + len(CORRUPT_PAYLOADS)} deterministic fixtures.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
