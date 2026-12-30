#!/usr/bin/env bash
# needs: //tools/landmove:landmove //tools/landfit:landfit //tools/landmove:landmove_sample
# reads: tools/landmove/tests tools/repohome
set -euo pipefail
exec python3 -I -B "$(dirname "${BASH_SOURCE[0]}")/landmove_real.py" "$@"
