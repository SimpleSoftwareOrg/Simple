#!/usr/bin/env bash
# reads: tools/landcopy tools/landscan apps/factory/leaks/leaks.toml
set -euo pipefail
exec python3 -I -B "$(dirname "${BASH_SOURCE[0]}")/test_landcopy.py"
