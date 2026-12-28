#!/bin/sh
# A pretended Buck2 for the tests: what it says and gives back lies in the folder PLAN.
echo "$*" >> "$PLAN/calls"
echo "$GIT_DIR" > "$PLAN/gitdir"
case "$1" in
  uquery)
    case "$*" in *" - kind"*) cat "$PLAN/others" ;; *) cat "$PLAN/runs" ;; esac
    [ ! -f "$PLAN/asked" ] || { cat "$PLAN/asked" >&2; [ ! -f "$PLAN/next" ] || mv "$PLAN/next" "$PLAN/asked"; exit 1; } ;;
  aquery) cat "$PLAN/starts" ;;
  log) cat "$PLAN/worked" ;;
  build)
    cat "$PLAN/said" >&2
    for word; do case "$word" in @*) cp "${word#@}" "$PLAN/asked-for" ;; esac; done
    [ ! -f "$PLAN/died" ] || cp "$PLAN/died" "$PLAN/cgroup/memory.events"
    while [ "$1" != --build-report ]; do shift; done
    [ ! -f "$PLAN/report" ] || cp "$PLAN/report" "$2"
    [ ! -f "$PLAN/events" ] || cp "$PLAN/events" "$4"
    code="$(cat "$PLAN/code")"
    [ ! -f "$PLAN/next" ] || mv "$PLAN/next" "$PLAN/said"
    exit "$code" ;;
esac
