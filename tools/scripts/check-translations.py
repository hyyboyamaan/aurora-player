#!/usr/bin/env python3
"""Validate Qt .ts translation files: XML syntax, placeholders, and plural forms (Slice 144)."""

from __future__ import annotations

import pathlib
import re
import sys
import xml.etree.ElementTree as ET

ROOT = pathlib.Path(__file__).resolve().parents[2]
TS_DIR = ROOT / "translations"
PLACEHOLDER_RE = re.compile(r"%n|%\d+")


def main() -> int:
    errors: list[str] = []
    ts_files = sorted(TS_DIR.glob("*.ts"))
    if not ts_files:
        print("ERROR: No .ts files found in translations/", file=sys.stderr)
        return 1

    for path in ts_files:
        try:
            root = ET.fromstring(path.read_text(encoding="utf-8"))
        except ET.ParseError as exc:
            errors.append(f"{path.name}: XML parse error: {exc}")
            continue

        for msg in root.findall(".//message"):
            src = (msg.findtext("source") or "")
            src_placeholders = sorted(PLACEHOLDER_RE.findall(src))
            is_plural = msg.attrib.get("numerus") == "yes"
            trans = msg.find("translation")
            if trans is None:
                errors.append(f"{path.name}: missing <translation> for '{src}'")
                continue

            if is_plural:
                forms = trans.findall("numerusform")
                if len(forms) < 2:
                    errors.append(f"{path.name}: plural '{src}' has <2 numerusform entries")
                for nf in forms:
                    nf_placeholders = sorted(PLACEHOLDER_RE.findall(nf.text or ""))
                    if nf_placeholders != src_placeholders:
                        errors.append(f"{path.name}: placeholder mismatch in plural '{src}'")
            else:
                tr_placeholders = sorted(PLACEHOLDER_RE.findall(trans.text or ""))
                if tr_placeholders != src_placeholders:
                    errors.append(f"{path.name}: placeholder mismatch for '{src}'")

    if errors:
        for err in errors:
            print(f"TRANSLATION_CHECK_FAIL: {err}", file=sys.stderr)
        return 1

    print(f"Translation validation PASSED ({len(ts_files)} .ts files).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
