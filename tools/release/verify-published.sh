#!/usr/bin/env bash
set -euo pipefail

TAG="${1:-}"
ARTIFACT_DIR="${2:-build/release}"

if [ -z "$TAG" ]; then
  echo "Usage: $0 <tag> [artifact-dir]" >&2
  exit 2
fi

echo "Verifying release artifacts for ${TAG} in ${ARTIFACT_DIR}..."
test -s "${ARTIFACT_DIR}/aurora-sbom.cdx.json"
test -s "THIRD_PARTY_NOTICES.md"

if [ -f "${ARTIFACT_DIR}/SHA256SUMS" ]; then
  (cd "${ARTIFACT_DIR}" && sha256sum -c SHA256SUMS)
fi

echo "verify-published.sh PASSED for ${TAG}."
