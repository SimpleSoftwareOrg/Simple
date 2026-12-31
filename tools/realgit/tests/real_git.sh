#!/usr/bin/env bash
# needs: //tools/realgit:limit
set -euo pipefail
exec bash "$(dirname "${BASH_SOURCE[0]}")/test_realgit.sh" "$1"
