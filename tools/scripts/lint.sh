#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${1:-build}"
cd "$REPO_ROOT"

python3 tools/scripts/check-pins.py

if ! command -v clang-tidy >/dev/null 2>&1; then
    echo "ERROR: clang-tidy is not installed." >&2
    exit 1
fi

if [ ! -f "$BUILD_DIR/compile_commands.json" ]; then
    echo "ERROR: $BUILD_DIR/compile_commands.json not found. Run CMake configure first." >&2
    exit 1
fi

mapfile -t CPP_SOURCES < <(find src -type f -name '*.cpp')
if [ "${#CPP_SOURCES[@]}" -gt 0 ]; then
    clang-tidy -p "$BUILD_DIR" "${CPP_SOURCES[@]}"
fi

if command -v qmllint >/dev/null 2>&1; then
    mapfile -t QML_FILES < <(find src ui -type f -name '*.qml' 2>/dev/null || true)
    if [ "${#QML_FILES[@]}" -gt 0 ]; then
        if [ -d "$BUILD_DIR/apps/desktop" ]; then
            qmllint -I "$BUILD_DIR/apps/desktop" "${QML_FILES[@]}"
        else
            qmllint "${QML_FILES[@]}"
        fi
    fi
else
    echo "INFO: qmllint not found (Qt not installed); skipping QML lint."
fi

if [ -f "Cargo.toml" ] && command -v cargo >/dev/null 2>&1; then
    cargo clippy --all-targets -- -D warnings
fi

echo "lint PASSED."
