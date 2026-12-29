#!/usr/bin/env bash
# reads: tools/landscan apps/factory/leaks/leaks.toml
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ -z "${LANDSCAN_GITLEAKS:-}" ]; then
  LANDSCAN_GITLEAKS="${TMPDIR:-/tmp}/gitleaks"
  bash "$here/../gitleaks.sh" "$LANDSCAN_GITLEAKS"
fi
export LANDSCAN_GITLEAKS
exec python3 -B "$here/test_landscan.py" -v
