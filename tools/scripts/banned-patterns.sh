#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT_DIR"

echo "Checking for banned unsafe patterns in src/ and apps/..."

if grep -rnE '\bsystem\s*\(|\bpopen\s*\(|_popen\s*\(|\bdlopen\s*\(|LoadLibrary[AW]?\s*\(' src apps; then
  echo "ERROR: Banned shell/dynamic-load API found in src/ or apps/"
  exit 1
fi

if grep -rnE 'QProcess::startDetached\s*\(\s*"' src apps; then
  echo "ERROR: String-command QProcess::startDetached found; use argv list"
  exit 1
fi

echo "Banned-pattern guard PASSED."
