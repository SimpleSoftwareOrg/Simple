#!/bin/bash
# page.sh URL [RUN_FOLDER]: puts another job page behind the start page's link while the guest runs.
set -euo pipefail
. "$(cd "$(dirname "$0")" && pwd)/lib.sh"
[ $# = 1 ] || [ $# = 2 ] || desk_fail "usage: page.sh URL [RUN_FOLDER]"
run=${2:-$DESK_HOME/run}
desk_folder_ours "$run" || desk_fail "no guest folder at $run"
desk_page_ok "$1" "$run/hosts" || desk_fail "the page is not an address on a listed host"
desk_write_page "$1" "$run/config"
