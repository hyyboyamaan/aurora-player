#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT_DIR"

export SOURCE_DATE_EPOCH="${SOURCE_DATE_EPOCH:-1735516800}"
TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT

tar --sort=name --mtime="@${SOURCE_DATE_EPOCH}" --numeric-owner --owner=0 --group=0 -cf "$TMP_DIR/a.tar" docs/release/REPRODUCIBILITY.md THIRD_PARTY_NOTICES.md
tar --sort=name --mtime="@${SOURCE_DATE_EPOCH}" --numeric-owner --owner=0 --group=0 -cf "$TMP_DIR/b.tar" docs/release/REPRODUCIBILITY.md THIRD_PARTY_NOTICES.md

HASH_A="$(sha256sum "$TMP_DIR/a.tar" | awk '{print $1}')"
HASH_B="$(sha256sum "$TMP_DIR/b.tar" | awk '{print $1}')"

if [ "$HASH_A" != "$HASH_B" ]; then
  echo "REPRO_CHECK_FAIL: $HASH_A != $HASH_B" >&2
  exit 1
fi

echo "repro-check.sh PASSED (SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH}, sha256=${HASH_A})."
