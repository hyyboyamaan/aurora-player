#!/usr/bin/env python3
"""Verify that all dependency manifests and CMake fetch declarations are strictly pinned."""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path

FLOATING_REFS = {"main", "master", "head", "develop", "dev", "latest", "nightly"}

GIT_TAG_RE = re.compile(r"\bGIT_TAG\s+([^\s\)]+)", re.IGNORECASE)
FETCH_URL_RE = re.compile(r"FetchContent_Declare\s*\((.*?)\)", re.DOTALL | re.IGNORECASE)
CARGO_DEP_RE = re.compile(r'^\s*([A-Za-z0-9_-]+)\s*=\s*"([^"]+)"', re.MULTILINE)
GHA_USES_RE = re.compile(r"^\s*(?:-\s*)?uses:\s*([^\s#]+)", re.MULTILINE)
SHELL_COMMIT_RE = re.compile(r'^\s*([A-Z0-9_]+_COMMIT)\s*=\s*"([^"]+)"', re.MULTILINE)


def check_cmake_text(content: str, label: str) -> list[str]:
    errors: list[str] = []
    for match in GIT_TAG_RE.finditer(content):
        tag = match.group(1).strip("\"'")
        if tag.lower() in FLOATING_REFS or "*" in tag:
            errors.append(f"{label}: unpinned GIT_TAG '{tag}'")
    for block_match in FETCH_URL_RE.finditer(content):
        block = block_match.group(1)
        if re.search(r"\bURL\b", block) and not re.search(r"\bURL_HASH\s+SHA256=", block):
            errors.append(f"{label}: FetchContent_Declare with URL is missing URL_HASH SHA256=")
    return errors


def check_vcpkg_text(content: str, label: str) -> list[str]:
    errors: list[str] = []
    try:
        data = json.loads(content)
    except json.JSONDecodeError as exc:
        return [f"{label}: invalid JSON ({exc})"]

    baseline = data.get("builtin-baseline", "")
    if not re.fullmatch(r"[0-9a-fA-F]{40}", str(baseline)):
        errors.append(f"{label}: missing or invalid 40-char 'builtin-baseline' commit SHA")

    for dep in data.get("dependencies", []):
        if isinstance(dep, dict):
            ver = str(dep.get("version>=", ""))
            if ver:
                errors.append(f"{label}: floating 'version>=' is forbidden ({dep.get('name', '?')})")
    return errors


def check_cargo_text(content: str, label: str) -> list[str]:
    errors: list[str] = []
    for line in content.splitlines():
        if re.search(r'\bbranch\s*=\s*"', line):
            errors.append(f"{label}: floating git branch dependency is forbidden ({line.strip()})")
    for match in CARGO_DEP_RE.finditer(content):
        pkg, ver = match.group(1), match.group(2)
        if pkg in {"edition", "version", "name", "license", "rust-version"}:
            continue
        if ver == "*" or any(op in ver for op in ("^", "~", ">", "<")):
            errors.append(f"{label}: unpinned Cargo version '{ver}' for '{pkg}' (use '=X.Y.Z')")
    return errors


def check_workflow_text(content: str, label: str) -> list[str]:
    errors: list[str] = []
    for match in GHA_USES_RE.finditer(content):
        ref = match.group(1).strip("\"'")
        if ref.startswith("./") or ref.startswith("docker://"):
            continue
        if "@" not in ref:
            errors.append(f"{label}: GitHub Action '{ref}' is missing '@<40-char-sha>'")
            continue
        _, rev = ref.rsplit("@", 1)
        if not re.fullmatch(r"[0-9a-fA-F]{40}", rev):
            errors.append(f"{label}: GitHub Action '{ref}' must be pinned by 40-char commit SHA")
    return errors


def check_shell_commits_text(content: str, label: str) -> list[str]:
    errors: list[str] = []
    for match in SHELL_COMMIT_RE.finditer(content):
        var_name, commit = match.group(1), match.group(2)
        if commit.startswith("$("):
            continue
        if not re.fullmatch(r"[0-9a-fA-F]{40}", commit):
            errors.append(
                f"{label}: {var_name}='{commit}' must be an exact 40-char hex commit SHA (got {len(commit)} chars)"
            )
    return errors


def scan_repo(repo_root: Path) -> list[str]:
    errors: list[str] = []
    cmake_files = [repo_root / "CMakeLists.txt"] + sorted((repo_root / "cmake").glob("*.cmake"))
    for path in cmake_files:
        if path.is_file():
            errors.extend(check_cmake_text(path.read_text(encoding="utf-8"), str(path.relative_to(repo_root))))

    vcpkg_json = repo_root / "vcpkg.json"
    if vcpkg_json.is_file():
        errors.extend(check_vcpkg_text(vcpkg_json.read_text(encoding="utf-8"), "vcpkg.json"))

    for cargo_toml in repo_root.rglob("Cargo.toml"):
        if "target" in cargo_toml.parts or "build" in cargo_toml.parts:
            continue
        errors.extend(check_cargo_text(cargo_toml.read_text(encoding="utf-8"), str(cargo_toml.relative_to(repo_root))))

    workflows_dir = repo_root / ".github" / "workflows"
    if workflows_dir.is_dir():
        for wf in sorted(list(workflows_dir.glob("*.yml")) + list(workflows_dir.glob("*.yaml"))):
            errors.extend(check_workflow_text(wf.read_text(encoding="utf-8"), str(wf.relative_to(repo_root))))

    build_deps_sh = repo_root / "tools" / "scripts" / "build-linux-deps.sh"
    if build_deps_sh.is_file():
        errors.extend(check_shell_commits_text(build_deps_sh.read_text(encoding="utf-8"), "tools/scripts/build-linux-deps.sh"))

    return errors


def run_self_test() -> int:
    assert check_cmake_text("FetchContent_Declare(foo GIT_TAG v3.7.1)", "ok.cmake") == []
    assert check_cmake_text("FetchContent_Declare(foo GIT_TAG main)", "bad.cmake") != []
    assert check_cmake_text("FetchContent_Declare(foo URL https://example.com/a.tar.gz)", "bad_url.cmake") != []
    assert check_vcpkg_text('{"builtin-baseline": "' + "a" * 40 + '", "dependencies": ["sqlite3"]}', "ok.json") == []
    assert check_vcpkg_text('{"dependencies": ["sqlite3"]}', "bad.json") != []
    assert check_cargo_text('serde = "=1.0.210"', "ok.toml") == []
    assert check_cargo_text('serde = "^1.0"', "bad.toml") != []
    assert check_workflow_text("uses: actions/checkout@11bd71901bbe5b1630ceea73d27597364c9af683", "ok.yml") == []
    assert check_workflow_text("uses: actions/checkout@v4", "bad.yml") != []
    assert check_shell_commits_text('MPV_COMMIT="' + "a" * 40 + '"', "ok.sh") == []
    assert check_shell_commits_text('MPV_COMMIT="' + "a" * 39 + '"', "bad.sh") != []
    print("check-pins self-test: PASS")
    return 0


def main() -> int:
    if "--self-test" in sys.argv[1:]:
        return run_self_test()

    repo_root = Path(__file__).resolve().parents[2]
    errors = scan_repo(repo_root)
    if errors:
        for err in errors:
            print(f"ERROR: {err}", file=sys.stderr)
        return 1

    print("Dependency pin check PASSED: no unpinned dependencies detected.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
