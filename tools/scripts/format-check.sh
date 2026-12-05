#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$REPO_ROOT"

if ! command -v clang-format >/dev/null 2>&1; then
    echo "ERROR: clang-format is not installed." >&2
    exit 1
fi

mapfile -t CPP_FILES < <(find src tests -type f \( -name '*.cpp' -o -name '*.hpp' -o -name '*.h' -o -name '*.cc' \))
if [ "${#CPP_FILES[@]}" -gt 0 ]; then
    clang-format --dry-run --Werror "${CPP_FILES[@]}"
fi

if command -v qmlformat >/dev/null 2>&1; then
    mapfile -t QML_FILES < <(find src ui -type f -name '*.qml' 2>/dev/null || true)
    for qml in "${QML_FILES[@]}"; do
        qmlformat -n "$qml"
    done
else
    echo "INFO: qmlformat not found (Qt not installed); skipping QML format check."
fi

if [ -f "Cargo.toml" ] && command -v cargo >/dev/null 2>&1; then
    cargo fmt --all -- --check
fi

echo "format-check PASSED."
