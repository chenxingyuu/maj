#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

required_files=(
  "AGENTS.md"
  "docs/INDEX.md"
  "docs/ARCHITECTURE.md"
  "docs/QUALITY-GATES.md"
  "docs/PRODUCT_RULES.md"
)

missing=0
for rel in "${required_files[@]}"; do
  if [[ ! -f "${ROOT_DIR}/${rel}" ]]; then
    echo "MISSING: ${rel}"
    missing=1
  else
    echo "OK: ${rel}"
  fi
done

if [[ "${missing}" -ne 0 ]]; then
  echo "Repository harness validation failed."
  exit 1
fi

echo "Repository harness validation passed."
