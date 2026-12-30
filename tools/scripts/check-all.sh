#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
BUILD_DIR="${1:-build/dev-debug}"

cd "$ROOT_DIR"

python3 tools/scripts/verify-action-pins.py
python3 tools/scripts/check-pins.py
python3 tools/scripts/check_boundaries.py
python3 tools/scripts/check-contrast.py
python3 tools/scripts/lint-qml-tokens.py
python3 tools/scripts/check-secrets-spdx.py
bash tools/scripts/banned-patterns.sh
bash tools/scripts/format-check.sh

if [ -d "$BUILD_DIR" ]; then
  ctest --test-dir "$BUILD_DIR" --output-on-failure
fi

echo "check-all.sh PASSED."
