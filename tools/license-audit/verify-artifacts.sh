#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT_DIR"

python3 tools/license-audit/generate-sbom.py
test -s build/release/aurora-sbom.cdx.json
test -s THIRD_PARTY_NOTICES.md
python3 tools/scripts/supply-chain-gate.py

echo "verify-artifacts.sh PASSED (SBOM, THIRD_PARTY_NOTICES.md, and supply-chain gate verified)."
