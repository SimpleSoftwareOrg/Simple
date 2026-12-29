#!/usr/bin/env bash
# .github/ci/fuzz-cut.sh ALL SELECTED SHARDS SECONDS: the fuzz smokes of SELECTED (a file, one target a line, a part of ALL or all of it, each
# with the number of its seeds after a tab, or 1, fuzz-seeds.sh) cut into jobs, as lines "SHARD<TAB>TARGET" on stdout, shards from 1 without a
# gap. A target weighs its seconds in SECONDS (lines "TARGET<TAB>SECONDS", measured by a hosted run with one seed, docs/ci.md), or their mean
# when it has none there or no number.
# SHARDS is a number: at most so many jobs of about equal work. The targets stay in order, so neighbours, which share most of what they build,
# stay together. A target counts once for each seed, and 4 for its build. A selection takes as many jobs as its weight needs at the weight a job
# of all targets with one seed has.
# SHARDS is "SECONDS/MOST" (240/9): the fewest jobs with which each is estimated to take SECONDS by the clock, or as long as the slowest target
# alone; when MOST jobs do not do, the least more seconds with which they do. The slowest target first, each into the first job with room. A
# job takes 100 seconds, a quarter of the seconds of its runs (4 processors), and three quarters of its slowest run, which may begin last; the
# seeds after the first are a second round of the same kind (fuzz.sh). With FUZZ_SAY set it says on stderr
# how long the longest job may take (fuzz-tries.sh).
set -euo pipefail
export LC_ALL=C
[ $# = 4 ] && [[ "$3" =~ ^[1-9][0-9]*(/[1-9][0-9]*)?$ ]] || { echo "usage: .github/ci/fuzz-cut.sh ALL SELECTED SHARDS|SECONDS/MOST SECONDS" >&2; exit 2; }
awk -F'\t' -v shards="$3" -v say="${FUZZ_SAY:-}" '
  function clock(first, top, rest, next_top) { return 100 + first / 4 + top * 3 / 4 + rest / 4 + next_top * 3 / 4 }
  function max(a, b) { return a > b ? a : b }
  function pack(limit,    at, i, job, jobs) { # the number of jobs with which none takes longer than LIMIT, a target that is alone excepted
    split("", first); split("", top); split("", rest); split("", next_top)
    for (at = 1; at <= count; at++) {
      i = order[at]
      for (job = 1; job <= jobs; job++)
        if (clock(first[job] + once[i] + 4, max(top[job], once[i]), rest[job] + more[i], max(next_top[job], more[i] ? once[i] : 0)) <= limit) break
      if (job > jobs) jobs = job
      first[job] += once[i] + 4; top[job] = max(top[job], once[i]); rest[job] += more[i]; next_top[job] = max(next_top[job], more[i] ? once[i] : 0)
      job_of[i] = job
    }
    return jobs
  }
  input == "seconds" { if ($2 ~ /^[0-9]+(\.[0-9]+)?$/ && $2 < 100000) { seconds[$1] = $2; sum += $2; known++ } next }
  $0 == "" { next }
  { time = ($1 in seconds) ? seconds[$1] : (known ? sum / known : 0); seeds = input == "selected" && $2 ? $2 : 1; weight = time * seeds + 4 }
  input == "all" { whole += weight; next }
  { name[++count] = $1; load[count] = weight; part += weight; once[count] = time; more[count] = time * (seeds - 1) }
  END {
    if (count == 0) exit
    if (split(shards, number, "/") == 2) {
      limit = number[1]
      for (i = 1; i <= count; i++) {
        limit = max(limit, clock(once[i] + 4, once[i], more[i], more[i] ? once[i] : 0))
        for (at = i; at > 1 && load[order[at - 1]] < load[i]; at--) order[at] = order[at - 1]
        order[at] = i
      }
      while ((jobs = pack(limit)) > number[2]) limit *= 1.03
      if (say) printf "fuzz-cut: %d jobs of at most %d s (calculated)\n", jobs, limit + 0.999 > "/dev/stderr"
      for (job = 1; job <= jobs; job++) for (i = 1; i <= count; i++) if (job_of[i] == job) printf "%d\t%s\n", job, name[i]
      exit
    }
    jobs = whole > 0 ? part * shards / whole : 1
    jobs = jobs == int(jobs) ? jobs : int(jobs) + 1
    if (jobs > shards) jobs = shards
    for (at = 1; at <= count; at++) {
      slot = int((before + load[at] / 2) * jobs / part)
      before += load[at]
      if (slot != last || at == 1) { shard++; last = slot }
      printf "%d\t%s\n", shard, name[at]
    }
  }' input=seconds "$4" input=all "$1" input=selected "$2"
