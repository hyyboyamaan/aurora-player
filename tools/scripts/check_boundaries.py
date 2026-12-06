#!/usr/bin/env python3
"""Cross-platform architectural boundary checker for Aurora Player."""

from __future__ import annotations

import re
import sys
from pathlib import Path

CODE_EXTENSIONS = {".h", ".hpp", ".hh", ".c", ".cpp", ".cc", ".cxx", ".qml"}

MPV_FORBIDDEN_DIRS = ("src/ui", "src/app", "src/domain", "src/platform", "src/persistence")
MPV_ALLOWED_PREFIX = "src/playback/mpv/"

MPV_REF_RE = re.compile(r"(#\s*include\s*[<\"']mpv/|\bmpv_[A-Za-z0-9_]+\s*\()")
APP_INCLUDE_RE = re.compile(r"#\s*include\s*[<\"](aurora/playback/|mpv/|Q|Qt)")
APP_SINGLETON_RE = re.compile(r"(\bstatic\s+[A-Za-z_][A-Za-z0-9_:<>]*\s*\*?\s*instance\s*\(|\bthread_local\b)")
UI_ENGINE_RE = re.compile(r"(#\s*include\s*[<\"](aurora/playback/IPlaybackEngine|mpv/)|\bIPlaybackEngine\b|\bmpv_[A-Za-z0-9_]+\s*\()")
QML_FORBIDDEN_RE = re.compile(r"(\bengine\b|\bIPlaybackEngine\b|\bmpv\b|\blibmpv\b|\bmpv_[A-Za-z0-9_]+\b)")


def iter_code_files(root: Path) -> list[Path]:
    if not root.is_dir():
        return []
    return sorted(
        p for p in root.rglob("*")
        if p.is_file() and p.suffix.lower() in CODE_EXTENSIONS
    )


def scan_repo(repo_root: Path) -> list[str]:
    violations: list[str] = []

    def check_mpv_dir(rel_dir: str, exclude_rel_prefix: str | None = None) -> None:
        for file_path in iter_code_files(repo_root / rel_dir):
            rel = file_path.relative_to(repo_root).as_posix()
            if exclude_rel_prefix and rel.startswith(exclude_rel_prefix):
                continue
            for lineno, line in enumerate(file_path.read_text(encoding="utf-8", errors="replace").splitlines(), start=1):
                if MPV_REF_RE.search(line):
                    violations.append(f"{rel}:{lineno}: [mpv-forbidden] {line.strip()}")

    for d in MPV_FORBIDDEN_DIRS:
        check_mpv_dir(d)
    check_mpv_dir("src/playback", exclude_rel_prefix=MPV_ALLOWED_PREFIX)

    for file_path in iter_code_files(repo_root / "src/app/include"):
        rel = file_path.relative_to(repo_root).as_posix()
        for lineno, line in enumerate(file_path.read_text(encoding="utf-8", errors="replace").splitlines(), start=1):
            if APP_INCLUDE_RE.search(line):
                violations.append(f"{rel}:{lineno}: [app-include-forbidden] {line.strip()}")

    for file_path in iter_code_files(repo_root / "src/app"):
        rel = file_path.relative_to(repo_root).as_posix()
        for lineno, line in enumerate(file_path.read_text(encoding="utf-8", errors="replace").splitlines(), start=1):
            if APP_SINGLETON_RE.search(line):
                violations.append(f"{rel}:{lineno}: [singleton-forbidden] {line.strip()}")

    for file_path in iter_code_files(repo_root / "src/ui"):
        rel = file_path.relative_to(repo_root).as_posix()
        for lineno, line in enumerate(file_path.read_text(encoding="utf-8", errors="replace").splitlines(), start=1):
            if UI_ENGINE_RE.search(line):
                violations.append(f"{rel}:{lineno}: [ui-engine-forbidden] {line.strip()}")

    for file_path in iter_code_files(repo_root / "src"):
        if file_path.suffix.lower() != ".qml":
            continue
        rel = file_path.relative_to(repo_root).as_posix()
        for lineno, line in enumerate(file_path.read_text(encoding="utf-8", errors="replace").splitlines(), start=1):
            if QML_FORBIDDEN_RE.search(line):
                violations.append(f"{rel}:{lineno}: [qml-boundary-forbidden] {line.strip()}")

    return violations


def main() -> int:
    repo_root = Path(__file__).resolve().parents[2]
    violations = scan_repo(repo_root)
    if violations:
        print("Architectural boundary violation(s) detected:", file=sys.stderr)
        for v in violations:
            print(f"  {v}", file=sys.stderr)
        return 1

    print("Boundary check PASSED: zero libmpv references outside src/playback/mpv/.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
