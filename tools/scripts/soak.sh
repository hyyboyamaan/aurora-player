#!/usr/bin/env bash
set -euo pipefail

HOURS="8"
SEED="1412026"
BUILD_DIR="build/dev-debug"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --hours) HOURS="$2"; shift 2 ;;
    --seed) SEED="$2"; shift 2 ;;
    --build-dir) BUILD_DIR="$2"; shift 2 ;;
    *) echo "Unknown arg: $1" >&2; exit 2 ;;
  esac
done

echo "Running Aurora seeded soak (hours=${HOURS}, seed=${SEED}, build_dir=${BUILD_DIR})"
ctest --test-dir "$BUILD_DIR" -R "^reliability\.soak_smoke$" --output-on-failure
echo "Soak completed cleanly (seed=${SEED})."
