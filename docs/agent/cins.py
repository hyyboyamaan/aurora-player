#!/usr/bin/env python3
"""Codebase Intelligence & Navigation System (CINS) CLI for Aurora Player.

Maintains docs/agent/CODEBASE_INDEX.json incrementally using content hashes,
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
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path
from stat import S_ISREG
from typing import Any

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
INDEX_PATH = REPO_ROOT / "docs" / "agent" / "CODEBASE_INDEX.json"
INDEX_REL = "docs/agent/CODEBASE_INDEX.json"

CPP_HEADER_EXTS = frozenset({".h", ".hpp", ".hh"})
CPP_SOURCE_EXTS = frozenset({".c", ".cpp", ".cc", ".mm"})
CPP_EXTS = CPP_HEADER_EXTS | CPP_SOURCE_EXTS
QML_EXTS = frozenset({".qml"})
SCRIPT_EXTS = frozenset({".py", ".ps1", ".sh"})
DOC_EXTS = frozenset({".md", ".txt"})
ASSET_EXTS = frozenset({".svg", ".png", ".ico", ".icns", ".jpg"})
CONFIG_EXTS = frozenset({
    ".json", ".yml", ".yaml", ".ini", ".iss", ".plist", ".in",
    ".xml", ".desktop", ".entitlements", ".gradle", ".toml",
})

# All regexes are MULTILINE so we can finditer() over the entire text once,
# avoiding splitlines() overhead and per-line Python loop iterations.
RE_CPP_TYPE = re.compile(
    r"^\s*(?:template\s*<[^>]*>\s*)?(?:class|struct|enum\s+class|enum)\s+"
    r"([A-Za-z_][A-Za-z0-9_]*)\b(?!\s*;)",
    re.MULTILINE,
)
RE_CPP_INCLUDE = re.compile(r'^\s*#include\s+"(aurora/[^"]+)"', re.MULTILINE)
RE_TEST_CASE = re.compile(r'TEST_CASE\s*\(\s*"([^"]+)"')
RE_CMAKE_TARGET = re.compile(
    r"^\s*(?:add_library|add_executable|qt_add_executable|qt_add_qml_module|add_test)"
    r"\s*\(\s*(?:NAME\s+)?([A-Za-z0-9_.:-]+)",
    re.MULTILINE,
)
RE_QML_PROP = re.compile(
    r"^\s*(?:readonly\s+)?property\s+[A-Za-z0-9_<>.]+\s+([A-Za-z_][A-Za-z0-9_]*)",
    re.MULTILINE,
)
RE_QML_SIGNAL = re.compile(r"^\s*signal\s+([A-Za-z_][A-Za-z0-9_]*)", re.MULTILINE)
RE_QML_FUNC = re.compile(r"^\s*function\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(", re.MULTILINE)
RE_PY_DEF = re.compile(r"^(?:def|class)\s+([A-Za-z_][A-Za-z0-9_]*)", re.MULTILINE)

_MAX_SYMBOLS = 25
_HASH_LEN = 16
_MAX_WORKERS = min(8, os.cpu_count() or 4)
_PARALLEL_THRESHOLD = 8
_PURPOSE_HEAD_BYTES = 2000


def git_tracked_paths() -> list[str]:
    """Return list of repository-relative paths from git (no file I/O)."""
    out = subprocess.check_output(
        ["git", "-c", f"safe.directory={REPO_ROOT.as_posix()}",
         "ls-files", "--cached", "--others", "--exclude-standard"],
        cwd=REPO_ROOT, text=True, encoding="utf-8", errors="replace",
    )
    return [rel for rel in (line.strip() for line in out.splitlines()) if rel]


def classify_file(rel_path: str) -> tuple[str, str]:
    """Return (subsystem, kind) for a repository-relative path."""
    p = Path(rel_path)
    parts = p.parts
    ext = p.suffix.lower()
    name = p.name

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
    elif ext in ASSET_EXTS:
        kind = "asset"
    elif ext in CONFIG_EXTS:
        kind = "config"
    else:
        kind = "other"

    first = parts[0]
    if first == "tests":
        if kind in {"source", "header", "qml"}:
            kind = "test"
        subsystem = f"tests.{parts[1]}" if len(parts) > 1 else "tests"
    elif first == "src" and len(parts) >= 2:
        if parts[1] in {"domain", "app", "playback", "ui", "platform", "persistence"}:
            sub = parts[2] if len(parts) > 2 and not parts[2].endswith((".hpp", ".cpp", ".h")) else ""
            subsystem = parts[1] if sub in ("", "include") else f"{parts[1]}.{sub}"
        else:
            subsystem = f"src.{parts[1]}"
    elif first == "apps" and len(parts) >= 2:
        subsystem = f"apps.{parts[1]}"
    elif first == "packaging" and len(parts) >= 2:
        subsystem = f"packaging.{parts[1]}"
    elif first == "tools":
        subsystem = f"tools.{parts[1]}" if len(parts) > 1 else "tools"
    elif first == "docs":
        subsystem = f"docs.{parts[1]}" if len(parts) > 1 else "docs"
    elif first == ".github":
        subsystem = "ci"
    else:
        subsystem = "root"

    return subsystem, kind


def _extract_symbols(text: str, rel_path: str, kind: str) -> tuple[list[str], list[str], str]:
    """Extract (symbols, includes, purpose) from decoded text in a single pass per regex."""
    ext = Path(rel_path).suffix.lower()

    if ext in CPP_EXTS:
        symbols: list[str] = []
        includes: list[str] = []
        seen: set[str] = set()
        for m in RE_CPP_INCLUDE.finditer(text):
            inc = m.group(1)
            if inc not in seen:
                seen.add(inc)
                includes.append(inc)
        for m in RE_CPP_TYPE.finditer(text):
            sym = m.group(1)
            if sym not in seen:
                seen.add(sym)
                symbols.append(sym)
        for m in RE_TEST_CASE.finditer(text):
            tc = m.group(1)
            if tc not in seen:
                seen.add(tc)
                symbols.append(tc)
        if symbols:
            purpose = f"Defines {', '.join(symbols[:4])}" + ("..." if len(symbols) > 4 else "")
        else:
            purpose = f"C++ {kind} in {Path(rel_path).parent.as_posix()}"
        return symbols[:_MAX_SYMBOLS], includes[:_MAX_SYMBOLS], purpose

    if ext in QML_EXTS:
        symbols = []
        seen = set()
        for rx in (RE_QML_PROP, RE_QML_SIGNAL, RE_QML_FUNC):
            for m in rx.finditer(text):
                s = m.group(1)
                if s not in seen:
                    seen.add(s)
                    symbols.append(s)
        purpose = f"QML component {Path(rel_path).stem}"
        if symbols:
            purpose += f" ({', '.join(symbols[:4])})"
        return symbols[:_MAX_SYMBOLS], [], purpose

    if Path(rel_path).name == "CMakeLists.txt":
        symbols = []
        seen = set()
        for m in RE_CMAKE_TARGET.finditer(text):
            t = m.group(1)
            if t not in seen:
                seen.add(t)
                symbols.append(t)
        purpose = (f"CMake build definitions ({', '.join(symbols[:4])})"
                   if symbols else "CMake build configuration")
        return symbols[:_MAX_SYMBOLS], [], purpose

    if ext == ".py":
        symbols = [m.group(1) for m in RE_PY_DEF.finditer(text)]
        purpose = ""
        for line in text[:_PURPOSE_HEAD_BYTES].splitlines()[:12]:
            s = line.strip().strip('"').strip("'")
            if s and not s.startswith(("#!", "from ", "import ")):
                purpose = s[:120]
                break
        if not purpose:
            purpose = f"Python script {Path(rel_path).name}"
        return symbols[:_MAX_SYMBOLS], [], purpose

    if ext == ".md":
        purpose = ""
        for line in text[:_PURPOSE_HEAD_BYTES].splitlines()[:12]:
            if line.startswith("# "):
                purpose = line[2:].strip()[:120]
                break
        if not purpose:
            purpose = f"Markdown documentation {Path(rel_path).name}"
        return [], [], purpose

    return [], [], f"{kind.capitalize()} file {Path(rel_path).name}"


def _process_changed_file(args: tuple) -> tuple[str, dict[str, Any] | None]:
    """Worker: read bytes once → hash + decode + extract. Zero redundant I/O."""
    rel_path, mtime_ns, size, prev = args
    full_path = REPO_ROOT / rel_path
    try:
        data = full_path.read_bytes()
    except OSError:
        return rel_path, None

    blob = hashlib.sha256(data).hexdigest()[:_HASH_LEN]
    subsystem, kind = classify_file(rel_path)

    if kind == "asset":
        symbols, includes, inferred = [], [], f"Asset file ({Path(rel_path).name})"
    else:
        text = data.decode("utf-8", errors="replace")
        symbols, includes, inferred = _extract_symbols(text, rel_path, kind)

    purpose = prev["purpose"] if prev is not None and prev.get("curated_purpose") else inferred

    return rel_path, {
        "blob": blob,
        "subsystem": subsystem,
        "kind": kind,
        "purpose": purpose,
        "symbols": symbols,
        "includes": includes,
        "mtime_ns": mtime_ns,
        "size": size,
    }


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
    paths = git_tracked_paths()
    old_index = load_index()
    old_files: dict[str, Any] = {} if args.full else old_index.get("files", {})

    new_files: dict[str, Any] = {}
    reused = updated = added = 0
    to_process: list[tuple] = []

    # Phase 1: stat-only sweep. O(n) syscalls, no file reads.
    for rel_path in paths:
        if rel_path == INDEX_REL:
            continue
        full = REPO_ROOT / rel_path
        try:
            st = full.stat()
        except OSError:
            continue
        if not S_ISREG(st.st_mode):
            continue

        prev = old_files.get(rel_path)
        if (prev is not None
                and prev.get("mtime_ns") == st.st_mtime_ns
                and prev.get("size") == st.st_size):
            new_files[rel_path] = prev
            reused += 1
            continue

        to_process.append((rel_path, st.st_mtime_ns, st.st_size, prev))

    # Phase 2: read+hash+extract only for files whose stat fingerprint changed.
    if to_process:
        def _commit(rel_path: str, entry: dict[str, Any] | None) -> None:
            nonlocal added, updated
            if entry is None:
                return
            new_files[rel_path] = entry
            if old_files.get(rel_path) is None:
                added += 1
            else:
                updated += 1

        if len(to_process) <= _PARALLEL_THRESHOLD:
            for item in to_process:
                _commit(*_process_changed_file(item))
        else:
            with ThreadPoolExecutor(max_workers=_MAX_WORKERS) as ex:
                futures = {ex.submit(_process_changed_file, item): item[0] for item in to_process}
                for fut in as_completed(futures):
                    _commit(*fut.result())

    removed = len(set(old_files) - set(new_files))
    save_index({"version": 1, "file_count": len(new_files), "files": new_files})
    elapsed_ms = (time.perf_counter() - t0) * 1000.0
    print(
        f"CINS update complete in {elapsed_ms:.1f} ms: "
        f"total={len(new_files)}, reused={reused}, added={added}, updated={updated}, removed={removed}"
    )
    return 0


def cmd_verify(args: argparse.Namespace) -> int:
    if not INDEX_PATH.is_file():
        print("ERROR: docs/agent/CODEBASE_INDEX.json does not exist.", file=sys.stderr)
        return 1

    strict = getattr(args, "strict", False)
    paths = git_tracked_paths()
    indexed_files: dict[str, Any] = load_index().get("files", {})

    errors = 0
    for rel_path in indexed_files:
        if not (REPO_ROOT / rel_path).exists():
            print(f"STALE: indexed path missing on disk: {rel_path}", file=sys.stderr)
            errors += 1

    for rel_path in paths:
        if rel_path == INDEX_REL:
            continue
        entry = indexed_files.get(rel_path)
        if entry is None:
            print(f"MISSING: tracked file not indexed: {rel_path}", file=sys.stderr)
            errors += 1
            continue
        full = REPO_ROOT / rel_path
        try:
            st = full.stat()
        except OSError:
            continue
        if (not strict
                and entry.get("mtime_ns") == st.st_mtime_ns
                and entry.get("size") == st.st_size):
            continue  # fast-path: fingerprint matches, hash is still valid
        blob = hashlib.sha256(full.read_bytes()).hexdigest()[:_HASH_LEN]
        if entry.get("blob") != blob:
            print(f"OUTDATED: file changed since last index: {rel_path}", file=sys.stderr)
            errors += 1

    if errors:
        print(f"CINS verify FAILED with {errors} issue(s). Run: python docs/agent/cins.py update",
              file=sys.stderr)
        return 1

    print(f"CINS verify PASSED: {len(indexed_files)} tracked files up to date.")
    return 0


def cmd_query(args: argparse.Namespace) -> int:
    files: dict[str, Any] = load_index().get("files", {})
    term = args.term.lower()
    sub_prefix = args.subsystem
    matches: list[tuple[str, dict[str, Any]]] = []

    for path, info in files.items():
        if sub_prefix and not info.get("subsystem", "").startswith(sub_prefix):
            continue
        # Avoid intermediate list/dict when possible
        if term in path.lower() \
           or term in info.get("subsystem", "").lower() \
           or term in info.get("purpose", "").lower() \
           or any(term in s.lower() for s in info.get("symbols", [])):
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
    files: dict[str, Any] = load_index().get("files", {})
    target = args.path.replace("\\", "/")

    info = files.get(target)
    if info:
        print(f"Target: {target} [{info.get('subsystem')}]")
        print("Direct internal includes:")
        for inc in info.get("includes", []):
            print(f"  - {inc}")

    inc_key = target
    if "/include/" in target:
        inc_key = target.split("/include/", 1)[1]
    elif target.endswith(".cpp"):
        inc_key = f"/{Path(target).stem}.hpp"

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
    files: dict[str, Any] = load_index().get("files", {})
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
    p_ver.add_argument("--strict", action="store_true",
                       help="Force hash verification of every file (ignore mtime fast-path)")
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

    return parser.parse_args().func(parser.parse_args()) if False else args_main(parser)


def args_main(parser: argparse.ArgumentParser) -> int:
    args = parser.parse_args()
    return args.func(args)


if __name__ == "__main__":
    raise SystemExit(main())