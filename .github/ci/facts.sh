#!/usr/bin/env bash
# .github/ci/facts.sh pack LISTING DIR: the gate's facts (<name>_facts) that a test job has built, from Buck2's LISTING (target, space, path), as
#   DIR/facts.tar.zst with the list facts.listing in it, whose paths begin at the archive.
# .github/ci/facts.sh join DIR OUT: unpacks every facts.tar.zst below DIR into OUT and writes OUT/listing, one list with whole paths. A target that two
#   archives hold stands in it once. Exit 1 without any archive or any facts: an empty judgement is no judgement.
# .github/ci/facts.sh judge DIR OUT: joins, builds what judges and runs tools/facts_rules/check.sh over all of it (docs/ci.md, `facts`).
# .github/ci/facts.sh threads OUT: builds and runs every test that declares `threads = True` under ThreadSanitizer, which sees two threads that touch the
#   same data. Writes OUT.listing, OUT.err and OUT.report (test.sh, results.sh). Exit 1 when one fails, and when no test declares threads.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
fail() { echo "facts: $1" >&2; exit 1; }

pack() {
  local listing="$1" dir="$2" work
  work="$(mktemp -d)"
  awk -v root="$PWD/" '
    { space = index($0, " "); target = substr($0, 1, space - 1); path = substr($0, space + 1) }
    target ~ /_facts$/ && path ~ /\/facts\.json$/ {
      if (index(path, root) == 1) path = substr(path, length(root) + 1)
      if (path ~ /^\//) { print "facts: outside of the checkout: " path > "/dev/stderr"; exit 1 }
      print target " " path
    }' "$listing" > "$work/facts.listing"
  mkdir -p "$dir"
  { echo facts.listing; cut -d' ' -f2- "$work/facts.listing" | sort -u; } > "$work/files"
  tar -cf - -C "$work" facts.listing -C "$PWD" --no-recursion -T <(tail -n +2 "$work/files") | zstd -q -T0 -3 -o "$dir/facts.tar.zst"
  echo "facts: $(wc -l < "$work/facts.listing") modules, $(stat -c %s "$dir/facts.tar.zst") bytes"
  rm -rf -- "$work"
}

join() {
  local dir="$1" out="$2" archive part number=0
  mkdir -p "$out"
  out="$(cd "$out" && pwd)"
  : > "$out/all"
  while IFS= read -r archive; do
    number=$((number + 1)) part="$out/$number"
    mkdir "$part"
    zstd -q -dc "$archive" | tar -xf - -C "$part"
    awk -v part="$part" '{ space = index($0, " "); print substr($0, 1, space) part "/" substr($0, space + 1) }' "$part/facts.listing" >> "$out/all"
  done < <(find "$dir" -name facts.tar.zst | sort)
  [ "$number" -gt 0 ] || fail "no test job has left facts"
  awk '!seen[$1]++' "$out/all" > "$out/listing"
  [ -s "$out/listing" ] || fail "the $number archives hold no facts"
  echo "facts: $(wc -l < "$out/listing") modules from $number test jobs"
}

judge() {
  local out="$2" extra
  join "$1" "$out"
  mapfile -t extra < <("$here/../../tools/facts_rules/check.sh" --extra)
  [ "${#extra[@]}" -gt 0 ] || fail "check.sh names nothing to build"
  "$here/in-image.sh" "$here/downloads.sh" build --config-file .github/ci/local.buckconfig --target-platforms toolchains//:linux_release --console simple \
    --show-full-output "${extra[@]}" > "$out/judge.listing"
  cat "$out/judge.listing" >> "$out/listing"
  "$here/../../tools/facts_rules/check.sh" "$out/listing" "$out/judged"
}

threads() {
  local out="$1" code=0
  local -a tests=()
  "$here/in-image.sh" gate/tools/buck2 uquery --config-file .github/ci/local.buckconfig 'attrfilter(threads, True, kind("^ctest_results$", //...))' \
    > "$out.query" 2> "$out.err" || { tail -n 20 "$out.err"; fail "Buck2 could not name the tests with threads"; }
  mapfile -t tests < <(grep '_results$' "$out.query" || true)
  [ "${#tests[@]}" -gt 0 ] || fail "no test declares threads"
  printf 'under ThreadSanitizer: %s\n' "${tests[@]}"
  "$here/in-image.sh" "$here/test.sh" tsan "$out" "${tests[@]}" 2> "$out.err" || code=$?
  [ "$code" = 0 ] || grep -E -A 12 'Action failed|BUILD FAILED|^Error|Command failed' "$out.err" | head -n 200 || true
  "$here/results.sh" "$out.listing" "$here/quarantine.txt" "$out.report" || code=1
  [ "$(grep -c '_results ' "$out.listing")" = "${#tests[@]}" ] || { echo "facts: not every test with threads has run"; code=1; }
  exit "$code"
}

case "${1:-}:$#" in
  pack:3) pack "$2" "$3" ;;
  join:3) join "$2" "$3" ;;
  judge:3) judge "$2" "$3" ;;
  threads:2) threads "$2" ;;
  *) echo "usage: facts.sh pack LISTING DIR | join DIR OUT | judge DIR OUT | threads OUT" >&2; exit 2 ;;
esac
