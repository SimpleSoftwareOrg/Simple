#!/usr/bin/env bash
# .github/ci/width.sh EVENT: how wide a run of EVENT may be and which of the 43 places its test and fuzz jobs take, as lines for
# $GITHUB_OUTPUT. One line of the table below is all there is to change for an event (docs/ci.md, "Shards by time" and "Runners"):
#   shards       test jobs of a run of everything: release,san
#   smokes       fuzz jobs of a run of everything
#   tests, fuzz  a run of a selection: SECONDS/MOST, the time a job shall take by the clock and the most jobs (plan.sh, fuzz-cut.sh)
#   from, many   the places FROM to FROM + MANY - 1 (rb-legs-<place>) belong to this event
#   step         a run takes its places one after the other from its run number times STEP
set -euo pipefail
[ $# = 1 ] || { echo "usage: .github/ci/width.sh EVENT" >&2; exit 2; }
case "$1" in
  #                   shards smokes tests fuzz    from many step
  merge_group | push) set -- 3,7 8 240/12 240/6    0 18 11 ;;
  *)                  set -- 3,5 8 240/14 240/7   18 25 16 ;;
esac
printf 'shards=%s\nsmokes=%s\ntests=%s\nfuzz=%s\nfrom=%s\nmany=%s\nstep=%s\n' "$@"
