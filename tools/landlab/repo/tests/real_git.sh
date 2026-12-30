#!/usr/bin/env bash
# reads: tools/landlab/repo gate .buckconfig .buckroot .github/ci/local.buckconfig .github/ci/quarantine.txt .github/ci/results.sh
set -euo pipefail
exec python3 -I -B "$(dirname "${BASH_SOURCE[0]}")/test_makelab.py"
