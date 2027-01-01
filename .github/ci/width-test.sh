#!/usr/bin/env bash
# .github/ci/width-test.sh [ROUNDS]: a selection cut by time (plan.sh with SECONDS/MOST, fuzz-cut.sh and fuzz-seeds.sh the same way): every target of
# every selected package is in exactly one job of each mode and every fuzz smoke in exactly one job, for random selections (ROUNDS of them,
# 12), the whole tree, a table of times that is missing, broken or foreign, one giant package, and the smallest number of jobs; no run has more
# jobs than MOST. How timings.sh and timings-join.sh count a package that was cut. And that test.sh, with a stand-in Buck2, builds everything but
# the test runs first, and says so when it cannot. That both steps of ci.yml take a list of any length. And that places.sh takes the free
# places first, with a stand-in for GitHub. The packages are those of the repository; the names of their targets are made from the names in their
# BUCK files. Run by the `checks` job from Simple's root.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
n=0 bad=0 rounds="${1:-12}"
is() { # is NAME EXPECTED ACTUAL
  n=$((n + 1))
  [ "$2" = "$3" ] || { bad=1; printf 'width-test: %s: expected\n%s\ngot\n%s\n' "$1" "$2" "$3"; }
}
row() { printf '%s\t%s\t%s\n' "$@"; }
picked() { # picked SEED COUNT FILE: COUNT random lines of FILE, in order
  awk -v seed="$1" 'BEGIN { srand(seed) } { printf "%.9f\t%s\n", rand(), $0 }' "$3" | sort | awk -F'\t' -v count="$2" 'NR <= count { print $2 }' | sort
}
select_() { # select_ RELEASE SAN: a selection of the packages in two files
  mkdir -p "$work/select"
  echo some > "$work/select/scope"
  cp "$1" "$work/select/release"
  cp "$2" "$work/select/san"
}
planned() { # planned NAME TIMINGS SECONDS/MOST TARGETS: plans the selection; every target of it is in one job of each mode, in the jobs 1 to at most MOST
  local mode said
  said="$("$here/plan.sh" 3,5 "$2" "$work/select" "$3" "$4" 2> "$work/err")" || said='{"include": [{"mode": "failed"}]}'
  printf '%s\n' "$said" > "$work/matrix"
  is "$1: at most ${3#*/} jobs, numbered from 1" true "$(jq --argjson most "${3#*/}" '(.include | length <= $most) and
    ([.include | group_by(.mode)[] | (map(.shard) == [range(1; length + 1)])] | all) and all(.include[]; .packages != "" and .seconds >= 0)' "$work/matrix")"
  for mode in release san; do
    jq -r --arg mode "$mode" '.include[] | select(.mode == $mode) | .packages | split(" ")[]' "$work/matrix" |
      awk 'FILENAME == ARGV[1] { package = $0; sub(/:.*/, ":", package); names[package] = names[package] $0 "\n"; next }
        /:$/ { printf "%s%s\n", names[$0], $0; next } { print; package = $0; sub(/:.*/, ":", package); if (!seen[package]++) print package }' "$4" - | sort > "$work/have"
    awk 'FILENAME == ARGV[1] { wanted["simple//" $0 ":"] = 1; print "simple//" $0 ":"; next }
      { package = $0; sub(/:.*/, ":", package) } package in wanted' "$work/select/$mode" "$4" | sort > "$work/want"
    is "$1: every target once ($mode)" "" "$(diff "$work/want" "$work/have" | head -n 5)"
  done
}
jobs() { jq '.include | length' "$work/matrix"; }

git ls-files '*BUCK' | grep -v '^gate/' | sed -n 's#/BUCK$##p' | sort > "$work/packages"
# shellcheck disable=SC2016 # awk's own $0
git ls-files '*BUCK' | grep -v '^gate/' | xargs awk '
  { package = FILENAME; sub(/\/BUCK$/, "", package) }
  /^c_[a-z]+\(/ { test = /^c_test/ }
  /^ +name = "/ { name = $0; sub(/^ +name = "/, "", name); sub(/".*/, "", name); label = "simple//" package ":" name
    print label; print label "_facts_san"; if (test) { print label "_results"; print label "_coverage" } }' | sort -u > "$work/targets"
is "the names of the repository's targets are found" true "$([ "$(wc -l < "$work/targets")" -gt 10000 ] && echo true)"
: > "$work/none"

for round in $(seq "$rounds"); do
  count=$((round * round * 5 - 4))
  picked "$round" "$count" "$work/packages" > "$work/a"
  picked "$((round + 100))" "$((count / 2 + 1))" "$work/packages" > "$work/b"
  select_ "$work/a" "$work/b"
  planned "$count random packages" "$here/timings.tsv" "$((120 + round * 20))/$((2 + round))" "$work/targets"
done
select_ "$work/packages" "$work/packages"
planned "the whole tree" "$here/timings.tsv" 240/16 "$work/targets"
is "the whole tree takes all jobs it may" 16 "$(jobs)"
# pack.sh: what the job plan hands on holds the same lists, and is far from the half million characters that GitHub takes.
"$here/pack.sh" < "$work/matrix" > "$work/small"
is "packed, every job has its list" "" "$(for job in $(seq 0 15); do
  diff <(jq -r ".include[$job].packages" "$work/matrix") <(jq -r ".include[$job].packages" "$work/small" | "$here/pack.sh" -d) > /dev/null || echo "job $job"; done)"
is "packed, nothing else is changed" "" "$(diff <(jq -c 'del(.include[].packages)' "$work/matrix") <(jq -c 'del(.include[].packages)' "$work/small") | head -c 300)"
is "packed, the whole tree is one line of less than 100,000 characters" "1 true" "$(wc -l < "$work/small") $([ "$(wc -c < "$work/small")" -lt 100000 ] && echo true)"
is "a matrix without jobs or lists stays as it is" '{"include":[]} {"include":[{"mode":"san"}]}' "$(for matrix in '{"include": []}' '{"include": [{"mode": "san"}]}'; do "$here/pack.sh" <<< "$matrix"; done | xargs -d '\n')"
is "a broken word, an empty one and an empty list are errors" "1 1 1" "$(for word in 'H4sI!' '' "$(printf '' | gzip -9n | base64 -w 0)"; do
  if "$here/pack.sh" -d <<< "$word" > /dev/null 2>&1; then echo 0; else echo 1; fi; done | xargs)"
planned "the whole tree in fewer jobs" "$here/timings.tsv" 240/12 "$work/targets"
cp "$work/matrix" "$work/whole" && echo all > "$work/select/scope"
"$here/plan.sh" 240/12 "$here/timings.tsv" "$work/select" 240/16 "$work/targets" > "$work/all" 2> /dev/null || : > "$work/all"
listed() { jq -r '.include[] | .mode as $mode | .packages | split(" ")[] | "\($mode) \(.)"' "$1" | sort; }
is "a run of everything can be cut by time too, each target once, in as many jobs" "true 12" "$(listed "$work/all" | sed 's/:.*//' | sort -u | diff -q - <(listed "$work/whole" | sed 's/:.*//' | sort -u) > /dev/null &&
  [ -z "$(listed "$work/all" | uniq -d | head -n 1)" ] && echo true) $(jq '.include | length' "$work/all")"
san() { jq '[.include[] | select(.mode == "san")] | length' "$1"; }
is "a run of everything gives san more of the jobs, whose estimate is too short there" true "$([ "$(san "$work/all")" -gt "$(san "$work/whole")" ] && echo true)"
is "a run of everything with fixed numbers cuts no package" "8 0" "$("$here/plan.sh" 3,5 "$here/timings.tsv" "$work/select" 240/16 "$work/targets" 2> /dev/null |
  jq -r '"\(.include | length) \([.include[].packages | split(" ")[] | select(endswith(":") | not)] | length)"')"
echo none > "$work/select/scope"
is "nothing selected is no job, however everything is cut" "0 0" "$(for shards in 3,5 240/12; do "$here/plan.sh" "$shards" "$here/timings.tsv" "$work/select" 240/16 "$work/targets" 2> /dev/null | jq '.include | length'; done | xargs)"
select_ "$work/packages" "$work/packages"
planned "two jobs are enough for anything" "$here/timings.tsv" 240/2 "$work/targets"
picked 7 40 "$work/packages" > "$work/a"
{ cat "$work/a"; echo apps/club/app; } | sort -u > "$work/b"
select_ "$work/a" "$work/b"
planned "without names no package is cut" "$here/timings.tsv" 240/16 "$work/none"
is "without names no package is cut, really" 0 "$(jq -r '.include[].packages' "$work/matrix" | tr ' ' '\n' | grep -vc ':$' || true)"
planned "no table" "$work/lost" 240/16 "$work/targets"
planned "an empty table" "$work/none" 240/16 "$work/targets"
{ row san apps/club/app many; row san apps/club/app:gone_test 900; row release gone 7; printf 'san\n\t\t\n'; row san apps/club/app -5; } > "$work/torn"
planned "a broken table" "$work/torn" 240/16 "$work/targets"
select_ "$work/none" "$work/b"
planned "nothing in release" "$here/timings.tsv" 240/16 "$work/targets"
echo tools/clockcheck > "$work/a"
select_ "$work/a" "$work/a"
planned "one small package" "$here/timings.tsv" 240/16 "$work/targets"
is "one small package has one job in each mode" 2 "$(jobs)"

# One giant package: tests whose names begin alike, a library named after a test, and names with two underscores.
echo giant > "$work/a"
select_ "$work/none" "$work/a"
mkdir "$work/giant" && cd "$work/giant" && git init -q . && mkdir giant && touch giant/BUCK giant/a.c && git add .
for target in a a_b a_b_c z z__long kit kit_test; do
  echo "simple//giant:$target"
  case "$target" in kit) ;; *) printf 'simple//giant:%s\n' "${target}_results" "${target}_facts" "${target}__more_of_it" ;; esac
done | sort > "$work/names"
{ row san giant 2000; row san giant:a 400; row san giant:a_b 300; row san giant:a_b_c 300; row san giant:z 300; row san giant:z__long 200; row san giant:kit_test 300; } > "$work/times"
planned "a giant package" "$work/times" 300/9 "$work/names"
is "a giant package is cut" true "$([ "$(jobs)" -gt 1 ] && echo true)"
is "a test's targets stay with it" 6 "$(jq -r '.include[].packages' "$work/matrix" | awk '{ split("", here); for (i = 1; i <= NF; i++) here[$i] = 1
  for (label in here) if (label ~ /_results$/) { test = label; sub(/_results$/, "", test); if ((test in here) && (test "_facts" in here) && (test "__more_of_it" in here)) whole++ } }
  END { print whole + 0 }')"
planned "a giant package and room for two jobs" "$work/times" 300/2 "$work/names"
is "a giant package takes no more than the jobs there are" 2 "$(jobs)"
row san giant 9000 > "$work/times"
planned "a giant package whose tests have no times" "$work/times" 240/16 "$work/names"
is "a giant package has as many parts as tests at most" 6 "$(jobs)"
for number in $(seq 11 22); do printf 'simple//giant:%s\n' "t$number" "t${number}_results"; done | sort > "$work/twelve"
{ row san giant 9000; for number in $(seq 11 22); do row san "giant:t$number" 1; done; } > "$work/times"
planned "a giant package that only builds" "$work/times" 240/16 "$work/twelve"
is "a part does not repeat more than its own work" 6 "$(jobs)"
{ row san giant 3000; for number in $(seq 11 22); do row san "giant:t$number" 200; done; } > "$work/times"
planned "a giant package that only tests" "$work/times" 300/16 "$work/twelve"
is "what belongs to single tests is divided with them" "true" "$(jq '[.include[].seconds] | (max - min) <= 251 and (add | . > 3000 and . < 3000 + 90 * length + 1)' "$work/matrix")"
{ row san giant 9000; for test in a a_b a_b_c z z__long kit_test; do row san "giant:$test" 1400; done; } > "$work/times"
planned "a giant package of giant tests" "$work/times" 240/16 "$work/names"
is "no part is without a test" 6 "$(jobs)"
cd "$here/../.."

action() { # action PACKAGE TARGET CATEGORY SECONDS: an action-end event as Buck2 logs it
  printf '{"Event":{"data":{"SpanEnd":{"data":{"ActionExecution":{"key":{"owner":{"TargetLabel":{"label":{"package":"%s","name":"%s"}}}},"name":{"category":"%s"},"wall_time_us":%s000000}}}}}}\n' "$@"
}
{ action simple//p kit c_compile 20; action simple//p a_test c_compile 1; action simple//p a_test_results ctest_results 50; action simple//q lib c_compile 3; action gate//c c c_compile 9; } > "$work/actions"
"$here/timings.sh" san "$work/actions" > "$work/one"
is "the run of a test has a line of its own" "$(row san p 71.0; row san p:a_test 50.0; row san q 3.0)" "$(cat "$work/one")"
echo "simple//r: simple//p:a_test simple//p:a_test_results" > "$work/patterns"
"$here/timings.sh" san "$work/actions" "$work/patterns" > "$work/asked"
is "only the packages that the job was to test count, not what it built of others" "$(row san p 71.0; row san p:a_test 50.0)" "$(cat "$work/asked")"
{ row san p 52.0; row san p:b_test 30.0; } > "$work/two"
{ row san p 4.0; row san q 11.0; } > "$work/three"
joined() { rm -f "$work/new"; "$here/timings-join.sh" "$1" "$work/new" "$work/one" "$work/two" "$work/three" > /dev/null; cat "$work/new"; }
is "a package that was cut has all its tests" "$(row san p 102.0; row san p:a_test 50.0; row san p:b_test 30.0; row san q 11.0)" "$(joined "$work/none")"

# After a merge group that tested a selection: p was cut into two parts (asked, two), whose building is a part of what p builds (90 s, as the last whole
# run measured); v was tested whole; w and the smokes of others were not selected.
{ row release w 8.0; row san p 170.0; row san p:a_test 50.0; row san p:b_test 30.0; row san v 40.0; row san v:x_test 10.0; row san w 300.0; row san w:y_test 200.0; } > "$work/last"
{ row san v 60.0; row san v:x_test 20.0; } > "$work/three"
rm -f "$work/one" && cp "$work/asked" "$work/one"
is "what a selection did not test keeps its times, and a package that was cut keeps all its tests and its whole building" \
  "$(row release w 8.0; row san p 170.0; row san p:a_test 50.0; row san p:b_test 30.0; row san v 50.0; row san v:x_test 15.0; row san w 300.0; row san w:y_test 200.0)" "$(joined "$work/last")"
for _ in 1 2 3 4 5 6; do joined "$work/last" > "$work/again" && cp "$work/again" "$work/last"; done
is "six selections later p still has what it had" "$(row san p 170.0)" "$(grep -P '^san\tp\t' "$work/last")"

smokes() { # smokes NAME SELECTED SECONDS/MOST TABLE: every smoke in one job, with 1 to 5 seeds, in at most MOST jobs
  local have
  have="$("$here/fuzz-seeds.sh" "$work/fuzz" "$2" "$3" "$4" 2> /dev/null > "$work/seeds" && "$here/fuzz-cut.sh" "$work/fuzz" "$work/seeds" "$3" "$4" > "$work/cut" && cut -f2 "$work/cut" | sort)" || have=failed
  is "$1: every smoke once" "" "$(diff <(sort "$2") - <<< "$have" | head -n 5)"
  is "$1: 1 to 5 seeds, at most ${3#*/} jobs without a gap" "" "$(awk -F'\t' '$2 !~ /^[1-5]$/' "$work/seeds"; cut -f1 "$work/cut" | uniq | awk -v most="${3#*/}" '$1 != NR || NR > most')"
}
grep -v '^#' "$here/fuzz-seconds.tsv" | cut -f1 > "$work/fuzz"
for round in $(seq "$rounds"); do
  picked "$round" "$((round * round * 2 - 1))" "$work/fuzz" > "$work/a"
  smokes "$((round * round * 2 - 1)) random smokes" "$work/a" "$((140 + round * 20))/$round" "$here/fuzz-seconds.tsv"
done
smokes "all smokes" "$work/fuzz" 240/9 "$here/fuzz-seconds.tsv"
smokes "no table of smokes" "$work/a" 240/9 "$work/none"
smokes "a broken table of smokes" "$work/a" 240/9 "$work/torn"
printf 'slow\t900\na\t80\nb\t80\nc\t80\nd\t10\n' > "$work/table"
printf 'a\nb\nc\nd\nslow\n' > "$work/a"
cp "$work/a" "$work/fuzz" && echo other >> "$work/fuzz"
smokes "one slow smoke" "$work/a" 240/9 "$work/table"
is "a slow smoke is alone, the others end no later than it" "slow|a b c d" "$(awk -F'\t' '{ all[$1] = all[$1] (all[$1] == "" ? "" : " ") $2 } END { print all[1] "|" all[2] all[3] }' "$work/cut")"
printf 'a\nb\nc\nd\n' > "$work/a"
smokes "smokes that fit" "$work/a" 240/9 "$work/table"
is "smokes of 80 s have fewer seeds, those of 10 s all five" "a3 b3 c3 d5" "$(tr -d '\t' < "$work/seeds" | paste -sd ' ')"

# test.sh with a stand-in Buck2 that writes its calls down. QUERY=broken: each query fails, QUERY=unaudited: that of the audits; BUILD=broken: the first build does.
mkdir -p "$work/tree/gate/tools" && cat > "$work/tree/gate/tools/buck2" <<'STUB'
#!/usr/bin/env bash
case "$1" in
  log) cat "${EVENTS:-/dev/null}" ;;
  cquery) printf '%s\n' "${@:9}" > asked # after the query and three flags with their values
    [ "$QUERY" != broken ] || { echo "::error::no such target" >&2; exit 3; }
    if [ "$2" = "attrfilter(audit_needed, True, %Ss)" ]; then
      [ "$QUERY" != unaudited ] || { echo "::error::no such attribute" >&2; exit 3; }
      echo "simple//p:a_test_results (toolchains//:linux_san#1)"
      exit 0
    fi
    printf 'simple//p:%s (toolchains//:linux_san#1)\n' a_test a_test_results kit
    case "$2" in # the reports of the gate, by the kinds of their rules
      "%Ss except kind('^(c_facts|c_san_facts|c_structure_rule)$', %Ss)") [ "$QUERY" != renamed ] || echo "simple//p:kit_structure (toolchains//:linux_san#1)" ;;
      %Ss) printf 'simple//p:%s (toolchains//:linux_san#1)\n' a_test_facts_san kit_structure ;;
      *) exit 4 ;;
    esac ;;
  build) echo "$*" | sed -E 's/--config-file [^ ]* |--target-platforms [^ ]* |--console [^ ]* //g' >> calls
    case "$BUILD $*" in broken*-j*) exit 0 ;; broken*) exit 5 ;; esac ;;
esac
STUB
chmod 755 "$work/tree/gate/tools/buck2"
tested() { # tested QUERY BUILD [REPORTS]: what test.sh says on stdout, its exit status and the builds it called
  (cd "$work/tree" && rm -f calls && QUERY="$1" BUILD="$2" TEST_REPORTS="${3:-}" TEST_JOBS=2 "$here/test.sh" san "$work/ran" simple//p: 2> /dev/null; echo "exit $?"; cat calls)
}
first="build --skip-incompatible-targets simple//p:a_test simple//p:kit simple//p:a_test_facts_san simple//p:kit_structure simple//p:a_test_results[needed]"
second="build -j 2 --skip-incompatible-targets --show-full-output simple//p:"
is "everything but the test runs is built first" "$(printf 'exit 0\n%s\n%s' "$first" "$second")" "$(tested good good | grep -v '^phases:')"
is "without the reports, neither build names one, and every test runs" \
  "$(printf 'exit 0\nbuild --skip-incompatible-targets simple//p:a_test simple//p:kit simple//p:a_test_results[needed]\nbuild -j 2 --skip-incompatible-targets --show-full-output simple//p:a_test simple//p:a_test_results simple//p:kit')" \
  "$(tested good good off | grep -v '^phases:')"
is "without the reports, a list that fails builds and tests all" "$(printf '::warning\ncquery: ::error::no such target\nexit 0\n%s' "$second")" \
  "$(tested broken good off | grep -v '^phases:' | sed 's/^::warning .*/::warning/')"
is "a report that the kinds no longer catch is built, with a warning" "::warning title=The san job builds reports that no test reads::1 targets are named" \
  "$(tested renamed good off | grep -o '^::warning .* targets are named')"
is "audits that cannot be listed are a warning, and run with the tests" "$(printf '::warning\ncquery: ::error::no such attribute\nexit 0\n%s\n%s' "${first% *}" "$second")" \
  "$(tested unaudited good | grep -v '^phases:' | sed 's/^::warning .*/::warning/')"
is "a first build that fails stays red" "exit 5" "$(tested good broken | grep '^exit')"
is "a list that fails is a warning with Buck2's words, no command of theirs, and all is built and tested" \
  "$(printf '::warning\ncquery: ::error::no such target\nexit 0\n%s' "$second")" "$(tested broken good | grep -v '^phases:' | sed 's/^::warning .*/::warning/')"
# The two steps of ci.yml that take a job's list, as they stand there, with a list longer than Linux takes in one word (131,071 bytes): no bash would
# start with it in the environment. Stand-ins for the container, the verdict and the record; test.sh and timings.sh are the real ones.
awk 'BEGIN { for (i = 1; i <= 6000; i++) printf "%ssimple//p:a_test_with_a_name_%d", (i == 1 ? "" : " "), i }' > "$work/long"
is "the list is too long for one word" "true true" "$([ "$(wc -c < "$work/long")" -gt 131072 ] && echo true) $(env LIST="$(cat "$work/long")" true 2> /dev/null || echo true)"
jq -Rc '{include: [{packages: .}]}' "$work/long" | "$here/pack.sh" | jq -r '.include[0].packages' > "$work/packed"
mkdir -p "$work/tree/.github" "$work/temp" && cp -R "$here" "$work/tree/.github/ci"
printf '#!/usr/bin/env bash\nexec "$@"\n' > "$work/tree/.github/ci/in-image.sh"
printf '#!/usr/bin/env bash\n' > "$work/tree/.github/ci/results.sh"
# shellcheck disable=SC2016 # the stand-in's own words
printf '#!/usr/bin/env bash\nwhile [ "$1" != --scope ]; do shift; done\nprintf %%s "$2" > scope\n' > "$work/tree/.github/ci/gate-record"
awk -f "$here/yaml.awk" "$here/../workflows/ci.yml" | jq '.jobs.test.steps' > "$work/steps"
step_of() { # step_of NAME WORDS: the one step with these words, as the program NAME.sh with the list in its place
  jq -j --arg words "$2" --rawfile listed "$work/packed" '[.[] | select((.run // "") | contains($words))]
    | if length != 1 then error("not one step has \($words)") else .[0] end
    | if [.env[] | tostring | contains("matrix.packages")] | any then error("the list of a test job stands in the environment") else . end
    | .run | split("${{ matrix.packages }}") | join($listed)' "$work/steps" > "$work/$1.sh"
}
step_of build '.github/ci/test.sh "$MODE"'
step_of report '.github/ci/timings.sh '
step() { # step NAME: runs it as ci.yml's shell does
  (cd "$work/tree" && QUERY=good BUILD=good EVENTS="$work/actions" RUNNER_TEMP="$work/temp" MODE=san SHARD=3 TEST_REPORTS=off TEST_JOBS=2 VERDICT=success BASE=x \
    bash --noprofile --norc -euo pipefail "$work/$1.sh" > "$work/said" 2>&1; echo "exit $?")
}
is "a job with a list of any length builds and tests" "exit 0" "$(step build)"
is "Buck2 gets every target of it once, as a word of its own" "" "$(diff <(tr ' ' '\n' < "$work/long"; echo) "$work/tree/asked" | head -n 5)"
is "the list is no reason to compile beside the tests" "" "$(grep '^::warning' "$work/said")"
is "its report is written" "exit 0" "$(step report)"
is "and has the times of what the list names" "$(row san p 142.0; row san p:a_test 100.0)" "$(cat "$work/temp/report/san-3.timings")"
is "the record of the run has the beginning of the list" "$(head -c 2000 "$work/long")" "$(cat "$work/tree/scope")"

# places.sh: a stand-in for `gh api` that answers from the file `held` (PLACE JOBS SINCE), with jq's own filters
mkdir "$work/gh"
cat > "$work/gh/gh" << 'STUB'
#!/usr/bin/env bash
[ "${ANSWERS:-}" != none ] || { echo '{"message":"Server Error"}'; exit 1; }
for word; do case "$word" in repos/o/r/actions/concurrency_groups*) url="$word" ;; esac; done
while [ "$1" != --jq ]; do shift; done
case "$url" in
  *'?per_page=100') awk '{ print "rb-legs-" $1, $3 } END { print "ci-pr-7 2026-01-01T00:00:00Z"; print "rb-legs-x 2026-01-01T00:00:00Z" }' "$HELD" |
      jq -R -s '{concurrency_groups: [split("\n")[] | select(. != "") | split(" ") | {group_name: .[0], last_acquired_at: .[1]}]}' ;;
  */rb-legs-*) [ "${ANSWERS:-}" != list ] || exit 1
    awk -v place="${url##*/rb-legs-}" '$1 == place { print "{\"total_count\": " $2 "}"; found = 1 } END { exit !found }' "$HELD" ;;
esac | jq -r "$2"
exit "${PIPESTATUS[0]}"
STUB
chmod 755 "$work/gh/gh"
at() { # at HELD PLACES.SH-WORDS...: the places in one line; HELD has one PLACE JOBS SINCE a line
  printf '%s\n' "$1" | sed '/^$/d' > "$work/held"
  shift
  PATH="$work/gh:$PATH" HELD="$work/held" GH_TOKEN="${TOKEN-t}" GITHUB_REPOSITORY=o/r "$here/places.sh" "$@" 2> "$work/said" | xargs
}
held=$'3 1 2026-12-30T01:00:00Z\n5 1 2026-12-30T01:10:00Z\n9 4 2026-12-30T00:00:00Z'
is "with nothing held, the places follow one another and go round" "8 9 0 1" "$(at "" 0 10 8 4)"
is "held places are left out while others are free" "2 4 6 7" "$(at "$held" 0 10 2 4)"
is "every place is free before one that is held" "2 4 6 7 8 0 1" "$(at "$held" 0 10 2 7)"
is "then the held ones: the fewest jobs, and of these the longest held" "2 4 6 7 8 0 1 3 5 9" "$(at "$held" 0 10 2 10)"
is "the longest held comes first wherever it stands" "4 6 7 8 9 0 1 2 5 3" "$(at $'3 1 2026-12-30T01:10:00Z\n5 1 2026-12-30T01:00:00Z' 0 10 4 10)"
is "places of others say nothing about the own ones" "41 42 43" "$(at $'3 1 2026-12-30T01:00:00Z\n40 1 2026-12-30T01:00:00Z\n63 1 2026-12-30T01:00:00Z' 41 22 0 3)"
is "a run that wants no place asks nobody" "" "$(ANSWERS=none at "" 0 10 2 0; cat "$work/said")"
is "no answer: the places follow one another as before" "9 0 1 2" "$(ANSWERS=none at "$held" 0 10 9 4)"
is "no token: the same" "9 0 1 2" "$(TOKEN='' at "$held" 0 10 9 4)"
is "no word about the number of jobs: a held place counts as one job" "0 1 2 4 6 7 8 9 3 5" "$(ANSWERS=list at "$held" 0 10 0 10)"
for first in 0 7 40; do
  is "all 41 places, each once, from $first on" "$(seq 0 40 | xargs)" "$(at "$held" 0 41 "$first" 41 | tr ' ' '\n' | sort -n | xargs)"
done
is "free own places are enough: nothing is lent" "2 4 6 7 8 0 1" "$(at "$held" 0 10 2 7 20/10/3)"
is "too few own ones: free ones of others come before the held own ones" "2 4 6 7 8 0 1 22 23 24" "$(at "$held" 0 10 2 10 20/10/3)"
is "so many that KEEP stay free, then the held own ones" "2 4 6 7 8 0 1 22 23 3" "$(at "$held" 0 10 2 10 20/10/8)"
is "no more free than KEEP: nothing is lent" "2 4 6 7 8 0 1 3 5 9" "$(at "$held" 0 10 2 10 20/10/10)"
is "held ones of others are not lent and do not count as free" "2 4 6 7 8 0 1 24 25 3" "$(at "$held"$'\n22 1 2026-12-30T01:00:00Z\n23 1 2026-12-30T01:00:00Z' 0 10 2 10 20/10/6)"
is "no answer: nothing is lent" "9 0 1 2" "$(ANSWERS=none at "$held" 0 10 9 4 20/10/0)"
is "a broken word about lending is refused" "" "$(at "" 0 10 0 4 20/10 || true)"
is "more jobs than places is refused" "" "$(at "" 0 10 0 11 || true)"
[ "$bad" = 0 ] || exit 1
echo "width-test: $n of $n cases ok"
