#!/usr/bin/env bash
# compare.sh WORK TESTS MODES: for gatetrial.sh, the tables from the files its steps left in WORK/out. It runs nothing.
# Three words are kept apart: a number, `did not exist` (that version has no such check, or no program of it names the rule), `did not run`.
# A report that cannot be read, or contradicts itself, did not run. A test target without an answer counts as a finding of its own, `no-answer`.
# A build of the tests that did not end with 0 is a row of tests.tsv and no finding: test.sh builds more than tests, and lists only what it built.
# Exit 0, or 1 when a check did not run or a target gave no answer.
set -euo pipefail
export LC_ALL=C
work=$1 tests=$2 modes=$3 out=$1/out tab=$'\t'
gate_of() { # gate_of SIDE CHECK
  if [ "$1" = after ]; then echo "$work/gates/new"; elif [ "$2" = structure ]; then echo "$work/gates/debt"; else echo "$work/gates/old"; fi
}
code_of() { cat "$out/$1/$2.code" 2> /dev/null || echo none; }

# Each reader writes CHECK.found: RULE, MODULE, FILE, FUNCTION; and CHECK.counts: RULE, NUMBER. It fails when the output is no answer.
read_structure() { # the scans are there, the lines have their form, and the exit code says what the lines say
  local at="$out/$1/structure" code beyond
  code=$(code_of "$1" structure)
  [ -s "$at.scans/targets.tsv" ] && [ -f "$at.scans/findings.jsonl" ] || return 1
  awk -F'\t' 'NF == 5 { next } NF == 3 && $1 == "count" && $3 ~ /^[0-9]+ findings, [0-9]+ beyond the baseline$/ { next } { exit 1 }' "$at.log" || return 1
  awk -F'\t' -v OFS='\t' 'NF == 5 { sub(/:[0-9]*$/, "", $3); print $1, $2, $3, $4 }' "$at.log" > "$at.found"
  awk -F'\t' -v OFS='\t' 'NF == 3 { split($3, word, " "); print $2, word[1] }' "$at.log" > "$at.counts"
  beyond=$(awk -F'\t' 'NF == 3 { split($3, word, " "); sum += word[3] } END { print sum + 0 }' "$at.log")
  [ "$beyond" = "$(wc -l < "$at.found")" ] || return 1
  [ "$code" = $((beyond > 0)) ]
}
read_report() { # read_report SIDE CHECK: one JSON report whose status fits its code and its findings; `internal-error` is the gate's own word for "no answer"
  local at="$out/$1/$2" status
  case $(code_of "$1" "$2") in 0) status=PASS ;; 1) status=FAIL ;; *) return 1 ;; esac
  jq -e -s --arg status "$status" 'length == 1 and (.[0] | (.findings | type == "array") and .status == $status
    and all(.findings[]; .rule | type == "string" and . != "internal-error") and (.status == "FAIL") == any(.findings[]; .severity == "error"))' \
    "$at.json" > /dev/null 2>&1 || return 1
  jq -r '.findings[] | [.rule, .module // "", .path // .file // "", .function // .name // ""] | @tsv' "$at.json" > "$at.found" 2> /dev/null || return 1
  cut -f1 "$at.found" | sort | uniq -c | awk -v OFS='\t' '{ print $2, $1 }' > "$at.counts"
}
read_results() { # read_results SIDE CHECK: TARGET, ID, pass|fail for every test; a target whose file is no answer gets the id * and `no answer`
  local at="$out/$1/$2" target path
  [ -s "$at.listing" ] && [ "$(code_of "$1" "$2")" != none ] || return 1
  : > "$at.tests"
  while read -r target path; do
    case $target in *_results) ;; *) continue ;; esac
    jq -r -s -e --arg target "$target" '(.[:-1]) as $all | [$all[] | select(.status == "pass" and .asserts > 0)] as $good
      | if ($all | length) > 0 and .[-1].summary == {total: ($all | length), passed: ($good | length)} and all($all[]; .status == "pass" or .status == "fail")
        then $all[] | [$target, .id, .status] | @tsv else error("no answer") end' "$path" >> "$at.tests" 2> /dev/null ||
      printf '%s\t*\tno answer\n' "$target" >> "$at.tests"
  done < "$at.listing"
  [ -s "$at.tests" ] && failing "$at"
}
read_random() { # OUT.verdicts of the product's fuzz.sh: 3 columns (TARGET, SEED, VERDICT) or 5 columns (TARGET, SEED, VERDICT, KIND, TRIES)
  local at="$out/$1/random" names="$out/$1/fuzz-names"
  [ -s "$at.verdicts" ] && [ "$(code_of "$1" fuzz-names)" = 0 ] || return 1
  rm -f "$at.passed-before"
  awk -F'\t' -v OFS='\t' -v reused_out="$at.passed-before" 'FILENAME == ARGV[1] { if (index($0, "//")) silent[$0] = 1; next }
    NF != 3 && NF != 5 { exit 1 }
    { kind = (NF == 5) ? $4 : "ordinary"
      if (kind != "ordinary" && kind != "long") exit 1
      if (NF == 5 && $5 !~ /^[1-9][0-9]*$/) exit 1
      if (seen[$1, kind, $2]++) exit 1
      delete silent[$1]
      label = (kind == "long" ? "long seed " : "seed ") $2 }
    $3 == "pass" { print $1, label, "pass"; next }
    $3 ~ /^passed before \(run [1-9][0-9]*\)$/ { print $1, label, "passed before"; reused++; next }
    $3 ~ /^fail rc=[0-9]+( \(.*\))?$/ { print $1, label, "fail"; next }
    { print $1, "*", "no answer" }
    END { for (target in silent) print target, "*", "no answer"; if (reused > 0) print reused > reused_out }' "$names.log" "$at.verdicts" > "$at.tests" && failing "$at"
}
failing() { # the failed tests, and once each target without an answer, in the form of findings
  awk -F'\t' -v OFS='\t' '$3 == "fail" { print "failed", $1, "", $2 }
    $3 == "no answer" && !seen[$1]++ { print "no-answer", $1, "", "*" }' "$1.tests" > "$1.found" || return 1
  cut -f1 "$1.found" | sort | uniq -c | awk -v OFS='\t' '{ print $2, $1 }' > "$1.counts"
  if grep -q '^no-answer' "$1.counts"; then missing=1; fi
}

checks=(structure buckfiles suppressions)
if [ "$tests" = 1 ]; then for mode in $modes; do checks+=("tests-$mode"); done; checks+=(random); fi
missing=0
for side in before after; do
  for check in "${checks[@]}"; do
    at="$out/$side/$check"
    if [ -f "$at.word" ] && [ "$(cat "$at.word")" = "did not exist" ]; then continue; fi
    rm -f "$at.word" "$at.found" "$at.counts" "$at.tests"
    case $check in
      structure) read_structure "$side" ;;
      buckfiles | suppressions) read_report "$side" "$check" ;;
      random) read_random "$side" ;;
      *) read_results "$side" "$check" ;;
    esac && echo ran > "$at.word" || { echo "did not run" > "$at.word"; missing=1; }
  done
done

knows() { # knows SIDE CHECK RULE: a program of that gate, not one of its tests, names the rule
  grep -rqF --include='*.c' --include='*.h' --include='*.py' --include='*.sh' --include='*.jq' --include='*.awk' --exclude-dir=tests --exclude='*_tests.c' \
    -- "\"$3\"" "$(gate_of "$1" "$2")"
}
cell() { # cell SIDE CHECK RULE
  local at="$out/$1/$2" word number
  word=$(cat "$at.word")
  [ "$word" = ran ] || { echo "$word"; return 0; }
  if [ "$3" = all ]; then awk -F'\t' '{ sum += $2 } END { print sum + 0 }' "$at.counts"; return 0; fi
  number=$(awk -F'\t' -v rule="$3" '$1 == rule { print $2 }' "$at.counts")
  if [ -n "$number" ]; then echo "$number"; elif [ "$3" = failed ] || [ "$3" = no-answer ] || knows "$1" "$2" "$3"; then echo 0; else echo "did not exist"; fi
}
new_keys() { # new_keys CHECK: what only the later version finds. A key in the baseline is old debt, whatever its details look like today
  local before="$out/before/$1" after="$out/after/$1" known
  known=$(mktemp "$out/known.XXXXXX")
  if [ -f "$before.found" ]; then sort -u "$before.found" > "$known"; fi
  if [ "$1" = structure ]; then cut -f3-6 "$work/trees/after/tools/debt/baseline.tsv" | sort -u - "$known" -o "$known"; fi
  sort -u "$after.found" | comm -23 - "$known" | sed "s/^/$1$tab/"
  rm -f "$known"
}

printf 'check\trule\tbefore\tafter\tnew keys\n' > "$work/table.tsv"
printf 'check\trule\tmodule\tfile\tfunction\n' > "$work/new-keys.tsv"
for check in "${checks[@]}"; do
  fresh=- was=$(cat "$out/before/$check.word") is=$(cat "$out/after/$check.word")
  if [ "$is" = ran ] && [ "$was" != "did not run" ]; then
    new_keys "$check" > "$out/fresh"
    cat "$out/fresh" >> "$work/new-keys.tsv"
    fresh=$(wc -l < "$out/fresh")
  fi
  printf '%s\tall\t%s\t%s\t%s\n' "$check" "$(cell before "$check" all)" "$(cell after "$check" all)" "$fresh" >> "$work/table.tsv"
  while IFS= read -r rule; do
    [ "$fresh" = - ] || fresh=$(awk -F'\t' -v rule="$rule" '$2 == rule' "$out/fresh" | wc -l)
    printf '%s\t%s\t%s\t%s\t%s\n' "$check" "$rule" "$(cell before "$check" "$rule")" "$(cell after "$check" "$rule")" "$fresh" >> "$work/table.tsv"
  done < <(cat "$out/before/$check.counts" "$out/after/$check.counts" 2> /dev/null | cut -f1 | sort -u)
done

printf 'check\ttarget\ttest\tbefore\tafter\n' > "$work/tests.tsv"
for check in "${checks[@]}"; do
  was=$(code_of before "$check") is=$(code_of after "$check")
  case $check in tests-*) [ "$was $is" = "0 0" ] || printf '%s\t*\t*\tbuild ended with %s\tbuild ended with %s\n' "$check" "$was" "$is" >> "$work/tests.tsv" ;; esac
  [ -f "$out/before/$check.tests" ] && [ -f "$out/after/$check.tests" ] || continue
  awk -F'\t' -v OFS='\t' -v check="$check" '
    { target[$1] = 1; side = FILENAME == ARGV[1] ? 1 : 2; there[side, $1] = 1; name[$1, $2] = 1; said[side, $1, $2] = $3 }
    function word(side, key, whole) { return (side, key) in said ? said[side, key] : (side, whole, "*") in said ? "no answer" : "no such test" }
    END {
      for (each in target) if (!((1, each) in there) || !((2, each) in there))
        print check, each, "*", ((1, each) in there) ? "built" : "did not build", ((2, each) in there) ? "built" : "did not build"
      for (key in name) { split(key, part, SUBSEP)
        if ((1, part[1]) in there && (2, part[1]) in there && (part[2] == "*" || word(1, key, part[1]) != word(2, key, part[1])))
          print check, part[1], part[2], word(1, key, part[1]), word(2, key, part[1]) }
    }' "$out/before/$check.tests" "$out/after/$check.tests" | sort >> "$work/tests.tsv"
done

versions() { # versions GATE: the flags its rules name, and what its toolchain file pins
  grep -o '"-[^" ]*"' "$1/rules/c.bzl" | tr -d '"' | sort -u | sed "s/^/flag$tab/"
  awk -v OFS='\t' '/^ *name = "/ { split($0, part, "\""); name = part[2] }
    /^ *(overlay_)?(url|sha256) = "/ { split($0, part, "\""); print "pin", name " " $1 " " part[2] }' "$1/toolchains/BUCK"
  printf 'pin\tbuck2 sha256 %s\n' "$(tr -d '[:space:]' < "$1/tools/buck2.version")"
}
printf 'kind\twhat\tin\n' > "$work/versions.tsv"
versions "$work/gates/old" | sort -u > "$out/versions.old"
versions "$work/gates/new" | sort -u > "$out/versions.new"
comm -23 "$out/versions.old" "$out/versions.new" | sed "s/\$/${tab}only before/" >> "$work/versions.tsv"
comm -13 "$out/versions.old" "$out/versions.new" | sed "s/\$/${tab}only after/" >> "$work/versions.tsv"

printf 'step\tbefore\tafter\n' > "$work/seconds.tsv"
for name in $(cd "$out" && ls before after | sed -n 's/\.seconds$//p' | sort -u); do
  was=$(cat "$out/before/$name.seconds" 2> /dev/null || echo -) is=$(cat "$out/after/$name.seconds" 2> /dev/null || echo -)
  printf '%s\t%s\t%s\n' "$name" "$was" "$is" >> "$work/seconds.tsv"
done
for name in table tests versions seconds; do cat "$work/$name.tsv"; echo; done
exit "$missing"
