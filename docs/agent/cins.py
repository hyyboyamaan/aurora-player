#!/usr/bin/env python3
"""Codebase Intelligence & Navigation System (CINS) CLI for Aurora Player.

Maintains docs/agent/CODEBASE_INDEX.json incrementally using Git blob hashes,
extracts C++/QML/CMake/Python symbols and internal dependencies, and provides
fast query, impact-analysis, and index-verification commands.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path
from typing import Any

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
INDEX_PATH = REPO_ROOT / "docs" / "agent" / "CODEBASE_INDEX.json"

CPP_HEADER_EXTS = {".h", ".hpp", ".hh"}
CPP_SOURCE_EXTS = {".c", ".cpp", ".cc", ".mm"}
QML_EXTS = {".qml"}
SCRIPT_EXTS = {".py", ".ps1", ".sh"}
DOC_EXTS = {".md", ".txt"}

RE_CPP_TYPE = re.compile(
    r"^\s*(?:template\s*<[^>]*>\s*)?(?:class|struct|enum\s+class|enum)\s+([A-Za-z_][A-Za-z0-9_]*)\b"
    r"(?!\s*;)"
)
RE_CPP_INCLUDE = re.compile(r'^\s*#include\s+"(aurora/[^"]+)"')
RE_TEST_CASE = re.compile(r'TEST_CASE\s*\(\s*"([^"]+)"')
RE_CMAKE_TARGET = re.compile(
    r"^\s*(?:add_library|add_executable|qt_add_executable|qt_add_qml_module|add_test)\s*\(\s*(?:NAME\s+)?([A-Za-z0-9_.:-]+)"
)
RE_QML_PROP = re.compile(r"^\s*(?:readonly\s+)?property\s+[A-Za-z0-9_<>.]+\s+([A-Za-z_][A-Za-z0-9_]*)")
RE_QML_SIGNAL = re.compile(r"^\s*signal\s+([A-Za-z_][A-Za-z0-9_]*)")
RE_QML_FUNC = re.compile(r"^\s*function\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(")
RE_PY_DEF = re.compile(r"^(?:def|class)\s+([A-Za-z_][A-Za-z0-9_]*)")


def git_tracked_files() -> dict[str, str]:
    """Return {relative_posix_path: sha256_short} for tracked + untracked non-ignored files."""
    out = subprocess.check_output(
        [
            "git",
            "-c",
            f"safe.directory={REPO_ROOT.as_posix()}",
            "ls-files",
            "--cached",
            "--others",
            "--exclude-standard",
        ],
        cwd=REPO_ROOT,
        text=True,
        encoding="utf-8",
        errors="replace",
    )
    tracked: dict[str, str] = {}
    for rel in out.splitlines():
        rel = rel.strip()
        if not rel or rel == "docs/agent/CODEBASE_INDEX.json":
            continue
        full = REPO_ROOT / rel
        if not full.is_file():
            continue
        digest = hashlib.sha256(full.read_bytes()).hexdigest()[:16]
        tracked[rel] = digest
    return tracked


def classify_file(rel_path: str) -> tuple[str, str]:
    """Return (subsystem, kind) for a repository-relative path."""
    p = Path(rel_path)
    parts = p.parts
    ext = p.suffix.lower()
    name = p.name

    # Determine kind
    if name == "CMakeLists.txt" or name.endswith(".cmake") or name == "CMakePresets.json":
        kind = "build"
    elif ext in CPP_HEADER_EXTS:
        kind = "header"
    elif ext in CPP_SOURCE_EXTS or ext == ".java":
        kind = "source"
    elif ext in QML_EXTS:
        kind = "qml"
    elif ext in SCRIPT_EXTS:
        kind = "script"
    elif ext in DOC_EXTS:
        kind = "docs"
    elif ext in {".svg", ".png", ".ico", ".icns", ".jpg"}:
        kind = "asset"
    elif ext in {".json", ".yml", ".yaml", ".ini", ".iss", ".plist", ".in", ".xml", ".desktop", ".entitlements", ".gradle", ".toml"}:
        kind = "config"
    else:
        kind = "other"

    if parts[0] == "tests":
        if kind in {"source", "header", "qml"}:
            kind = "test"
        subsystem = f"tests.{parts[1]}" if len(parts) > 1 else "tests"
    elif parts[0] == "src" and len(parts) >= 2:
        if parts[1] in {"domain", "app", "playback", "ui", "platform", "persistence"}:
            sub = parts[2] if len(parts) > 2 and not parts[2].endswith((".hpp", ".cpp", ".h")) else ""
            if sub == "include":
                subsystem = f"{parts[1]}"
            elif sub:
                subsystem = f"{parts[1]}.{sub}"
            else:
                subsystem = parts[1]
        else:
            subsystem = f"src.{parts[1]}"
    elif parts[0] == "apps" and len(parts) >= 2:
        subsystem = f"apps.{parts[1]}"
    elif parts[0] == "packaging" and len(parts) >= 2:
        subsystem = f"packaging.{parts[1]}"
    elif parts[0] == "tools":
        subsystem = f"tools.{parts[1]}" if len(parts) > 1 else "tools"
    elif parts[0] == "docs":
        subsystem = f"docs.{parts[1]}" if len(parts) > 1 else "docs"
    elif parts[0] == ".github":
        subsystem = "ci"
    else:
        subsystem = "root"

    return subsystem, kind


def extract_metadata(rel_path: str, kind: str) -> tuple[list[str], list[str], str]:
    """Extract (symbols, internal_includes, inferred_purpose) from a text file."""
    full_path = REPO_ROOT / rel_path
    if kind == "asset" or not full_path.is_file():
        return [], [], f"Asset file ({Path(rel_path).name})"

    try:
        text = full_path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return [], [], ""

    lines = text.splitlines()
    symbols: list[str] = []
    includes: list[str] = []
    purpose = ""

    ext = Path(rel_path).suffix.lower()
    if ext in CPP_HEADER_EXTS or ext in CPP_SOURCE_EXTS:
        for line in lines:
            m_inc = RE_CPP_INCLUDE.match(line)
            if m_inc:
                inc = m_inc.group(1)
                if inc not in includes:
                    includes.append(inc)
            m_type = RE_CPP_TYPE.match(line)
            if m_type:
                sym = m_type.group(1)
                if sym not in symbols:
                    symbols.append(sym)
            m_tc = RE_TEST_CASE.search(line)
            if m_tc:
                tc = m_tc.group(1)
                if tc not in symbols:
                    symbols.append(tc)
        if symbols:
            purpose = f"Defines {', '.join(symbols[:4])}" + ("..." if len(symbols) > 4 else "")
        else:
            purpose = f"C++ {kind} in {Path(rel_path).parent.as_posix()}"

    elif ext in QML_EXTS:
        for line in lines:
            for rx in (RE_QML_PROP, RE_QML_SIGNAL, RE_QML_FUNC):
                m = rx.match(line)
                if m:
                    sym = m.group(1)
                    if sym not in symbols:
                        symbols.append(sym)
        purpose = f"QML component {Path(rel_path).stem}"
        if symbols:
            purpose += f" ({', '.join(symbols[:4])})"

    elif Path(rel_path).name == "CMakeLists.txt":
        for line in lines:
            m = RE_CMAKE_TARGET.match(line)
            if m:
                t = m.group(1)
                if t not in symbols:
                    symbols.append(t)
        purpose = f"CMake build definitions ({', '.join(symbols[:4])})" if symbols else "CMake build configuration"

    elif ext == ".py":
        for line in lines:
            m = RE_PY_DEF.match(line)
            if m:
                symbols.append(m.group(1))
        for line in lines[:10]:
            s = line.strip().strip('"').strip("'")
            if s and not s.startswith("#!") and not s.startswith("from ") and not s.startswith("import "):
                purpose = s[:120]
                break
        if not purpose:
            purpose = f"Python script {Path(rel_path).name}"

    elif ext == ".md":
        for line in lines[:10]:
            if line.startswith("# "):
                purpose = line[2:].strip()[:120]
                break
        if not purpose:
            purpose = f"Markdown documentation {Path(rel_path).name}"

    else:
        purpose = f"{kind.capitalize()} file {Path(rel_path).name}"

    return symbols[:25], includes[:25], purpose


def load_index() -> dict[str, Any]:
    if not INDEX_PATH.is_file():
        return {"version": 1, "files": {}}
    with INDEX_PATH.open("r", encoding="utf-8") as f:
        return json.load(f)


def save_index(data: dict[str, Any]) -> None:
    INDEX_PATH.parent.mkdir(parents=True, exist_ok=True)
    with INDEX_PATH.open("w", encoding="utf-8", newline="\n") as f:
        json.dump(data, f, indent=2, sort_keys=True)
        f.write("\n")


def cmd_update(args: argparse.Namespace) -> int:
    t0 = time.perf_counter()
    tracked = git_tracked_files()
    old_index = load_index()
    old_files: dict[str, Any] = old_index.get("files", {}) if not args.full else {}

    new_files: dict[str, Any] = {}
    reused = 0
    updated = 0
    added = 0

    for rel_path, blob_hash in sorted(tracked.items()):
        # Skip indexing the index itself or transient scratch if any
        if rel_path == "docs/agent/CODEBASE_INDEX.json":
            continue
        prev = old_files.get(rel_path)
        if prev is not None and prev.get("blob") == blob_hash:
            new_files[rel_path] = prev
            reused += 1
            continue

        subsystem, kind = classify_file(rel_path)
        symbols, includes, inferred_purpose = extract_metadata(rel_path, kind)
        purpose = (
            prev["purpose"]
            if prev is not None and prev.get("curated_purpose")
            else inferred_purpose
        )
        new_files[rel_path] = {
            "blob": blob_hash,
            "subsystem": subsystem,
            "kind": kind,
            "purpose": purpose,
            "symbols": symbols,
            "includes": includes,
        }
        if prev is None:
            added += 1
        else:
            updated += 1

    removed = len(set(old_files.keys()) - set(new_files.keys()))
    out = {
        "version": 1,
        "file_count": len(new_files),
        "files": new_files,
    }
    save_index(out)
    elapsed_ms = (time.perf_counter() - t0) * 1000.0
    print(
        f"CINS update complete in {elapsed_ms:.1f} ms: "
        f"total={len(new_files)}, reused={reused}, added={added}, updated={updated}, removed={removed}"
    )
    return 0


def cmd_verify(_args: argparse.Namespace) -> int:
    if not INDEX_PATH.is_file():
        print("ERROR: docs/agent/CODEBASE_INDEX.json does not exist.", file=sys.stderr)
        return 1

    tracked = git_tracked_files()
    index = load_index()
    indexed_files: dict[str, Any] = index.get("files", {})

    errors = 0
    for rel_path in indexed_files:
        if not (REPO_ROOT / rel_path).exists():
            print(f"STALE: indexed path missing on disk: {rel_path}", file=sys.stderr)
            errors += 1

    for rel_path, blob_hash in tracked.items():
        if rel_path == "docs/agent/CODEBASE_INDEX.json":
            continue
        entry = indexed_files.get(rel_path)
        if entry is None:
            print(f"MISSING: tracked file not indexed: {rel_path}", file=sys.stderr)
            errors += 1
        elif entry.get("blob") != blob_hash:
            print(f"OUTDATED: file changed since last index: {rel_path}", file=sys.stderr)
            errors += 1

    if errors:
        print(f"CINS verify FAILED with {errors} issue(s). Run: python docs/agent/cins.py update", file=sys.stderr)
        return 1

    print(f"CINS verify PASSED: {len(indexed_files)} tracked files up to date.")
    return 0


def cmd_query(args: argparse.Namespace) -> int:
    index = load_index()
    files: dict[str, Any] = index.get("files", {})
    term = args.term.lower()
    matches: list[tuple[str, dict[str, Any]]] = []
    for path, info in files.items():
        if args.subsystem and not info.get("subsystem", "").startswith(args.subsystem):
            continue
        haystack = " ".join(
            [
                path,
                info.get("subsystem", ""),
                info.get("purpose", ""),
                " ".join(info.get("symbols", [])),
            ]
        ).lower()
        if term in haystack:
            matches.append((path, info))

    for path, info in matches[: args.limit]:
        syms = ", ".join(info.get("symbols", [])[:5])
        print(f"{path} [{info.get('subsystem')} | {info.get('kind')}]")
        print(f"  purpose: {info.get('purpose')}")
        if syms:
            print(f"  symbols: {syms}")
    print(f"Matches: {len(matches)} (showing {min(len(matches), args.limit)})")
    return 0


def cmd_impact(args: argparse.Namespace) -> int:
    index = load_index()
    files: dict[str, Any] = index.get("files", {})
    target = args.path.replace("\\", "/")

    info = files.get(target)
    if info:
        print(f"Target: {target} [{info.get('subsystem')}]")
        print("Direct internal includes:")
        for inc in info.get("includes", []):
            print(f"  - {inc}")

    # Match either exact path suffix or aurora/... header suffix
    inc_key = target
    if "/include/" in target:
        inc_key = target.split("/include/", 1)[1]
    elif target.endswith(".cpp"):
        stem = Path(target).stem
        inc_key = f"/{stem}.hpp"

    dependents: list[str] = []
    for path, entry in files.items():
        if path == target:
            continue
        for inc in entry.get("includes", []):
            if inc == inc_key or inc.endswith(inc_key):
                dependents.append(path)
                break

    print(f"Reverse dependents ({len(dependents)}):")
    for dep in sorted(dependents):
        print(f"  - {dep}")
    return 0


def cmd_stats(_args: argparse.Namespace) -> int:
    index = load_index()
    files: dict[str, Any] = index.get("files", {})
    by_kind: dict[str, int] = {}
    symbol_count = 0
    for info in files.values():
        k = info.get("kind", "other")
        by_kind[k] = by_kind.get(k, 0) + 1
        symbol_count += len(info.get("symbols", []))
    print(f"Indexed files: {len(files)}, Indexed symbols: {symbol_count}")
    for k, count in sorted(by_kind.items()):
        print(f"  {k}: {count}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Aurora Player CINS CLI")
    sub = parser.add_subparsers(dest="command", required=True)

    p_up = sub.add_parser("update", help="Incrementally update CODEBASE_INDEX.json")
    p_up.add_argument("--full", action="store_true", help="Force full re-index")
    p_up.set_defaults(func=cmd_update)

    p_ver = sub.add_parser("verify", help="Verify index matches tracked files")
    p_ver.set_defaults(func=cmd_verify)

    p_q = sub.add_parser("query", help="Search indexed files, symbols, and purposes")
    p_q.add_argument("term", help="Case-insensitive search term")
    p_q.add_argument("--subsystem", default="", help="Optional subsystem prefix filter")
    p_q.add_argument("--limit", type=int, default=20, help="Max results")
    p_q.set_defaults(func=cmd_query)

    p_imp = sub.add_parser("impact", help="Show direct includes and reverse dependents")
    p_imp.add_argument("path", help="Repository-relative file path")
    p_imp.set_defaults(func=cmd_impact)

    p_st = sub.add_parser("stats", help="Show index statistics")
    p_st.set_defaults(func=cmd_stats)

    args = parser.parse_args()
    return args.func(args)


if __name__ == "__main__":
    raise SystemExit(main())
