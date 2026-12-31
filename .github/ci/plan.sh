#!/usr/bin/env bash
# .github/ci/plan.sh SHARDS [TIMINGS [SELECTED [PART [TARGETS]]]]: the matrix of the test jobs, as JSON on stdout:
#   {"include": [{"mode": M, "shard": N, "packages": "simple//a: simple//b: ...", "seconds": S}, ...]}
# Every package of Simple (a directory with a BUCK file, gate/ excluded) is put into SHARDS shards per mode (N for N shards in release and in
# san, or R,S), the heaviest first, each to the lightest shard; or SHARDS is SECONDS/MOST, and everything is cut like a selection, below.
# A package weighs its seconds of action time in TIMINGS (lines
# "MODE<TAB>PACKAGE<TAB>SECONDS", from timings.sh, joined by timings-join.sh; the lines "MODE<TAB>PACKAGE:TEST<TAB>SECONDS" say how many of
# them are the run of each test). A package TIMINGS does not have weighs its C files (one more than their number) times the seconds per C file
# of the packages it has. Without TIMINGS every package weighs one more than its number of C files.
# SELECTED is select.sh's OUT: with the scope `some` only its packages are planned, and not in SHARDS shards but in as many as PART says,
# "SECONDS/MOST" (240/16): the fewest with which each job is estimated to take SECONDS by the clock, and at most MOST in both modes together; when
# MOST does not do, the least more seconds with which it does. With the scope `none` there is no shard.
# TARGETS is a file with the name of every target. In a selection, and in everything cut by time, a package that is alone too heavy for one job is then
# cut by its tests: a job gets
# some of its tests, by name, each with the targets named after it (<test>_results, <test>_facts_san, ...), and the first of its jobs also every
# target that belongs to no test. So each target is in one job. Without TARGETS such a package stays whole.
# Run from the root of Simple. A summary per mode goes to stderr.
set -euo pipefail
export LC_ALL=C
[ $# -ge 1 ] && [ $# -le 5 ] && [[ "$1" =~ ^([1-9][0-9]*(,[1-9][0-9]*)?|[1-9][0-9]{0,4}/([2-9]|[1-9][0-9]+))$ ]] && [[ "${4:-240/16}" =~ ^[1-9][0-9]{0,4}/([2-9]|[1-9][0-9]+)$ ]] ||
  { echo "usage: .github/ci/plan.sh SHARDS|R,S|SECONDS/MOST [TIMINGS [SELECTED [SECONDS/MOST [TARGETS]]]]" >&2; exit 2; }
# The seconds a job takes by the clock (docs/ci.md, "Shards by time", has the measurements): a fixed part (the runner, the compilers, and what
# the packages need of others), and one second for so many of building and for so many of running tests.
fixed=100 build_rate=4.6 run_rate=2.4
run_share=0.6 # of a package whose tests have no lines
shared=0.15 # of the building of a package that is cut, which each part repeats; the rest belongs to single tests (docs/ci.md)
timings="${2:-/dev/null}"
[ -r "$timings" ] || timings=/dev/null
selected="${3:-}"
part="${4:-240/16}"
targets="${5:-/dev/null}"
[ -r "$targets" ] || targets=/dev/null
scope=all
[ -z "$selected" ] || scope="$(cat "$selected/scope")"
timed=1 # cut by time
lag=0 # a san job of everything takes so many seconds longer than its estimate, beside a release job (docs/ci.md, "Shards by time")
[ "$scope" != all ] || lag=90
case "$scope $1" in some*) ;; */*) part="$1" ;; *) timed=0 ;; esac

packages="$(git ls-files '*BUCK' | grep -v '^gate/' | sed -n 's#/BUCK$##p' | sort -u)"
# C files per package: each C file belongs to the nearest directory above it that is a package
cfiles="$(git ls-files '*.c' | grep -v '^gate/' | awk 'NR == FNR { package[$0] = 1; next }
  { path = $0; while (index(path, "/") > 0) { sub(/\/[^\/]*$/, "", path); if (path in package) { count[path]++; next } } }
  END { for (p in count) print p "\t" count[p] }' <(printf '%s\n' "$packages") -)"

chosen() { # chosen: "MODE<TAB>PACKAGE" of the packages to plan
  local mode
  for mode in release san; do
    case "$scope" in
      all) printf '%s\n' "$packages" ;;
      some) cat "$selected/$mode" ;;
      none) ;;
      *) echo "plan: no scope '$scope'" >&2; return 1 ;;
    esac | sed "s/^/$mode\t/"
  done
}
cut_up() { # cut_up: "MODE<TAB>SHARD<TAB>WEIGHT<TAB>TARGETS" lines, one for each package or part of one
  awk -F'\t' -v timed="$timed" -v shards="$1" -v part="$part" \
    -v fixed="$fixed" -v build_rate="$build_rate" -v run_rate="$run_rate" -v run_share="$run_share" -v shared="$shared" -v lag="$lag" '
    input == "timings" { if ($3 + 0 > 0) seconds[$1, $2] = $3 + 0; next }
    input == "cfiles" { cfiles[$1] = $2; next }
    input == "packages" { if ($0 != "") name[++n] = $0; next }
    input == "chosen" { if ($2 != "") { chosen[$1, $2] = 1; wanted[$2] = 1 } next }
    { colon = index($0, ":"); package = substr($0, 9, colon - 9) } # simple//PACKAGE:NAME
    !(package in wanted) { next }
    { word = substr($0, colon + 1); target[package, ++targets[package]] = word
      if (word ~ /._results$/) { test[package, substr(word, 1, length(word) - 8)] = 1; tests[package]++ } }

    function up(x) { return x == int(x) && x > 0 ? x : int(x) + 1 }
    function owner(package, word) { # the test a target is named after, the longest name first; "" when it belongs to none
      while (!((package, word) in test)) { if (word !~ /_/) return ""; sub(/_[^_]*$/, "", word) }
      return word
    }
    function weigh(mode,    i, k, key, timed, files, rate, known) {
      for (i = 1; i <= n; i++) if ((mode, name[i]) in seconds) { timed += seconds[mode, name[i]]; files += 1 + cfiles[name[i]] }
      rate = files > 0 ? timed / files : 1
      for (i = 1; i <= n; i++) {
        weight[mode, i] = (mode, name[i]) in seconds ? seconds[mode, name[i]] : (1 + cfiles[name[i]]) * rate
        run[mode, i] = known = 0
        if (!((mode, name[i]) in chosen)) continue
        for (k = 1; k <= targets[name[i]]; k++) {
          key = mode SUBSEP name[i] ":" target[name[i], k]
          if ((name[i], target[name[i], k]) in test && key in seconds) { run[mode, i] += seconds[key]; known++ }
        }
        # a test without a line counts as the mean of the others of its package
        if (known) { mean[mode, i] = run[mode, i] / known; run[mode, i] += mean[mode, i] * (tests[name[i]] - known) }
        else { run[mode, i] = weight[mode, i] * run_share; mean[mode, i] = tests[name[i]] ? run[mode, i] / tests[name[i]] : 0 }
        build[mode, i] = weight[mode, i] > run[mode, i] ? weight[mode, i] - run[mode, i] : 0
      }
    }
    function atom(load, action, text) { load_of[++atoms] = load; action_of[atoms] = action; text_of[atoms] = text; total += load; if (load > top) top = load }
    function slices(mode, i, count,    p, k, at, s, best, word, m, order, heavy, load, text, slice, once, each, action, actions) { # package i in COUNT parts
      p = name[i]; once = build[mode, i] * shared; each = (build[mode, i] - once) / tests[p]
      for (k = 1; k <= targets[p]; k++) {
        word = target[p, k]
        if (!((p, word) in test)) continue
        heavy[word] = (mode, p ":" word) in seconds ? seconds[mode, p ":" word] : mean[mode, i]
        action[word] = heavy[word] + each; heavy[word] = heavy[word] / run_rate + each / build_rate
        for (at = ++m; at > 1 && heavy[order[at - 1]] < heavy[word]; at--) order[at] = order[at - 1]
        order[at] = word
      }
      for (at = 1; at <= m; at++) {
        best = 1
        for (s = 2; s <= count; s++) if (load[s] < load[best]) best = s
        load[best] += heavy[order[at]] + 0.001; actions[best] += action[order[at]]; slice[order[at]] = best
      }
      slice[""] = 1
      for (k = 1; k <= targets[p]; k++) { s = slice[owner(p, target[p, k])]; text[s] = text[s] (text[s] == "" ? "" : " ") "simple//" p ":" target[p, k] }
      for (s = 1; s <= count; s++) atom(once / build_rate + load[s], once + actions[s], text[s])
    }
    function gather(mode, room,    i, k, count, builds, runs, limit) { # the atoms of a mode: its packages, and with ROOM the parts of heavier ones
      atoms = total = top = 0
      for (i = 1; i <= n; i++) if ((mode, name[i]) in chosen) {
        if (!room) { atom(weight[mode, i], weight[mode, i], "simple//" name[i] ":"); continue }
        # Each part repeats the shared building, so a part that would do that for longer than its own work is not worth a machine.
        builds = build[mode, i] * shared / build_rate; runs = run[mode, i] / run_rate + build[mode, i] * (1 - shared) / build_rate
        limit = room > 2 * builds ? room : 2 * builds
        count = builds + runs > limit ? up(runs / (limit - builds)) : 1
        if (count > tests[name[i]]) count = tests[name[i]] + 0
        if (count > 1) slices(mode, i, count); else atom(builds + runs, weight[mode, i], "simple//" name[i] ":")
      }
      for (i = 1; i <= atoms; i++) { for (k = i; k > 1 && load_of[order_of[k - 1]] < load_of[i]; k--) order_of[k] = order_of[k - 1]; order_of[k] = i }
    }
    function fill(count,    i, s, best, load, most) { # the heaviest first, each to the lightest shard; the load of the heaviest shard
      for (i = 1; i <= atoms; i++) {
        best = 1
        for (s = 2; s <= count; s++) if (load[s] < load[best]) best = s
        load[best] += load_of[order_of[i]]; shard_of[order_of[i]] = best
        if (load[best] > most) most = load[best]
      }
      return most
    }
    function in_time(mode, clock,    room, count) { # the fewest shards of a mode that take CLOCK seconds, as far as their heaviest atom lets them
      room = clock > fixed + 1 ? clock - fixed : 1
      gather(mode, room)
      if (!atoms) return 0
      if (top > room) room = top
      for (count = up(total / room); count < atoms && fill(count) > room * 1.0001; count++) ;
      if (count > atoms) count = atoms
      return count
    }
    function print_out(mode, count,    i) {
      fill(count)
      for (i = 1; i <= atoms; i++) printf "%s\t%d\t%.1f\t%s\n", mode, shard_of[order_of[i]], action_of[order_of[i]], text_of[order_of[i]]
    }
    END {
      weigh("release"); weigh("san")
      if (!timed) {
        split(shards, number, ",")
        gather("release", 0); print_out("release", number[1])
        gather("san", 0); print_out("san", number[2] ? number[2] : number[1])
        exit
      }
      split(part, number, "/")
      for (clock = number[1]; ; clock *= 1.03) { release = in_time("release", clock); san = in_time("san", clock - lag); if (release + san <= number[2]) break }
      print_out("san", san)
      in_time("release", clock); print_out("release", release)
      printf "plan: a job of %d s, %d s wanted, at most %d jobs\n", clock, number[1], number[2] > "/dev/stderr"
    }' input=timings "$timings" input=cfiles <(printf '%s\n' "$cfiles") input=packages <(printf '%s\n' "$packages") input=chosen <(chosen) input=targets "$targets"
}

matrix="$(cut_up "$1" | jq -R -s -c '
    [split("\n")[] | select(. != "") | split("\t") | {mode: .[0], shard: (.[1] | tonumber), weight: (.[2] | tonumber), targets: .[3]}]
    | {include: (group_by(.mode, .shard) | map({mode: .[0].mode, shard: .[0].shard, packages: (map(.targets) | join(" ")), seconds: (map(.weight) | add | floor)}))}')"
printf '%s\n' "$matrix"
jq -r '.include | group_by(.mode)[] |
  "plan: \(.[0].mode): \(length) shards, \(map(.packages | split(" ") | map(sub(":.*"; ""))) | add | unique | length) packages, estimated seconds per shard: max \(map(.seconds) | max), min \(map(.seconds) | min), total \(map(.seconds) | add)"' <<< "$matrix" >&2
