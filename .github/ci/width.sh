#!/usr/bin/env bash
# .github/ci/width.sh EVENT [SWITCH]: how wide a run of EVENT may be and which of the 63 places its test and fuzz jobs take, as lines for
# $GITHUB_OUTPUT. SWITCH is what way.sh said: `on` when the queue selects. One line of the table below is all there is to change for an event
# (docs/ci.md, "Shards by time" and "Runners"):
#   shards       test jobs of a run of everything: release,san, or SECONDS/MOST as for a selection (tests)
#   smokes       fuzz jobs of a run of everything; in the queue with the switch on the most, cut by time and with shared tries (fuzz-split.sh)
#   tests, fuzz  a run of a selection: SECONDS/MOST, the time a job shall take by the clock and the most jobs (plan.sh, fuzz-cut.sh)
#   from, many   the places FROM to FROM + MANY - 1 (rb-legs-<place>) belong to this event
#   step         a run takes its places one after the other from its run number times STEP
#   lent         FROM/MANY/KEEP: when its own places are held, a run also takes free ones of these, as long as KEEP of them stay free (places.sh)
set -euo pipefail
[ $# = 1 ] || [ $# = 2 ] || { echo "usage: .github/ci/width.sh EVENT [SWITCH]" >&2; exit 2; }
case "$1 ${2:-}" in
  #                              shards smokes tests fuzz    from many step lent
  "merge_group on" | "push on") set -- 240/20 8 240/13 240/7   0 41 25 41/22/8 ;;
  "pull_request on")            set -- 3,5 8 240/10 240/7   41 22 13 0/41/20 ;;
  *" on")                       set -- 3,5 8 240/10 240/7   41 22 13 '' ;;
  "merge_group "* | "push "*)   set -- 3,7 8 240/12 240/6    0 27 17 '' ;;
  *)                            set -- 3,5 8 240/14 240/7   27 36 23 '' ;;
esac
printf 'shards=%s\nsmokes=%s\ntests=%s\nfuzz=%s\nfrom=%s\nmany=%s\nstep=%s\nlent=%s\n' "$@"
