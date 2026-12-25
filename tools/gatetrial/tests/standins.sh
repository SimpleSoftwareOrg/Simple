# Sourced by run.sh: a made-up product and a made-up gate with eight versions, in $top. No part of the real gate is used.
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1 GIT_AUTHOR_NAME=test GIT_AUTHOR_EMAIL=test GIT_COMMITTER_NAME=test GIT_COMMITTER_EMAIL=test
unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE

put() { mkdir -p "$(dirname "$1")"; cat > "$1"; }
commit() { git -C "$1" add -A; git -C "$1" commit -q -m "$2"; git -C "$1" rev-parse HEAD; }
result() { # result ID STATUS...: the lines of one results.jsonl
  local total=0 passed=0
  while [ $# -gt 0 ]; do
    echo "{\"id\":\"$1\",\"status\":\"$2\",\"asserts\":1,\"reason\":\"\"}"
    total=$((total + 1)); [ "$2" != pass ] || passed=$((passed + 1)); shift 2
  done
  echo "{\"summary\":{\"total\":$total,\"passed\":$passed}}"
}

make_product() {
  git init -q "$top/product"
  put "$top/product/lib/ds/due/due.c" <<< 'int due;'
  printf '1\t61\tfunction-length\tlib/ds/due:due\tlib/ds/due/due.c\tdue_at\t{"limit":50}\n' | put "$top/product/tools/debt/baseline.tsv"
  put "$top/product/.github/ci/test.sh" <<'S'
#!/usr/bin/env bash
code=0
gate/tools/buck2 runs
if [ -f gate/answers/broken ]; then sed 's/.*/Failed to build simple\/\/lib\/ds\/due:&/' gate/answers/broken >&2; code=3; fi
for file in gate/answers/"$1"/*; do echo "simple//lib/ds/due:$(basename "$file")_results $PWD/$file"; done > "$2.listing"
exit "$code"
S
  put "$top/product/.github/ci/fuzz.sh" <<'S'
#!/usr/bin/env bash
out=$1 code=0
shift
: > "$out.verdicts"
for target in "$@"; do
  if grep -qxF "$target" gate/answers/unbuilt 2> /dev/null; then code=1; else printf '%s\t1\tpass\n' "$target" >> "$out.verdicts"; fi
done
exit "$code"
S
  chmod +x "$top/product/.github/ci/"*.sh
  base=$(commit "$top/product" one)
  echo 'int due_too;' >> "$top/product/lib/ds/due/due.c"
  product=$(commit "$top/product" two)
}

rigor() { # a stand-in of the gate's program: buckfiles finds what stands in answers/buckfiles, suppressions finds nothing; 1 is FAIL
  cat <<'S'
#!/usr/bin/env bash
gate=$(cd "$(dirname "$0")" && while [ ! -d answers ]; do cd ..; done && pwd)
if [ "$1" = buckfiles ]; then cp "$gate/answers/buckfiles" "$5"; ! grep -q '"FAIL"' "$5"; else echo '{"status":"PASS","findings":[]}' > "$9"; fi
S
}
debt_sh() {
  cat <<'S'
#!/usr/bin/env bash
gate=$(cd "$(dirname "$0")/.." && pwd)
echo target > "$6/targets.tsv"; : > "$6/findings.jsonl"
cat "$gate/answers/structure"
! grep -q 'value=' "$gate/answers/structure"
S
}

make_gate() { # the versions old, debt, new, and five broken ones: silent, crashed, cut, unbuilt, program
  local gate="$top/gate" long='function-length\tlib/ds/due:due\tlib/ds/due/due.c:9\tdue_at\t{"limit":50,"more":1} value=61\n'
  git init -q "$gate"
  printf '#!/usr/bin/env bash\n[ "$1" = runs ] && echo run >> "%s/runs" || printf "root//lib/ds/due:%%s\\n" due_fuzz far_fuzz\n' "$top" | put "$gate/tools/buck2"
  rigor | put "$gate/gate/rigor"
  chmod +x "$gate/tools/buck2" "$gate/gate/rigor"
  printf 'buckfiles\nsuppressions\n' | put "$gate/gate/order.txt"
  put "$gate/tools/buck2.version" <<< 'aaaa'
  put "$gate/rules/c.bzl" <<< 'FLAGS = ["-Wall", "-Wold"]'
  printf 'x(\n    name = "llvm",\n    url = "https://example.invalid/18",\n    overlay_sha256 = "18",\n)\n' | put "$gate/toolchains/BUCK"
  echo '{"status":"FAIL","findings":[{"rule":"empty-label","severity":"error","path":"lib/ds/due/BUCK","line":2}]}' | put "$gate/answers/buckfiles"
  result due/at pass due/night pass | put "$gate/answers/release/due_at_test"
  result due/gone pass | put "$gate/answers/release/gone_test"
  old=$(commit "$gate" old)

  debt_sh | put "$gate/tools/debt.sh"
  printf '#!/bin/sh\nmkdir -p out/release\ncp gate/rigor out/release/rigor\n' | put "$gate/native/tools/cc_build.sh"
  chmod +x "$gate/native/tools/cc_build.sh"
  put "$gate/native/src/rules.c" <<< 'const char *const rules[] = {"function-length", "naked-loop"};'
  put "$gate/native/src/rules_tests.c" <<< 'const char *const other = "lost-result";'
  printf 'count\tfunction-length\t3 findings, 0 beyond the baseline\n' | put "$gate/answers/structure"
  debt=$(commit "$gate" debt)

  put "$gate/native/src/rules.c" <<< 'const char *const rules[] = {"function-length", "naked-loop", "lost-result"};'
  {
    printf "$long"
    printf 'lost-result\tlib/ds/due:due\tlib/ds/due/due.c:4\tdue_at\t{"call":"read"} value=1\n'
    printf 'count\tfunction-length\t2 findings, 1 beyond the baseline\ncount\tlost-result\t1 findings, 1 beyond the baseline\n'
  } | put "$gate/answers/structure"
  echo '{"status":"FAIL","findings":[{"rule":"empty-label","severity":"error","path":"lib/ds/due/BUCK","line":7},
    {"rule":"missing-owner","severity":"error","path":"lib/ds/due/BUCK","line":3}]}' | put "$gate/answers/buckfiles"
  put "$gate/rules/c.bzl" <<< 'FLAGS = ["-Wall", "-Wnew"]'
  sed -i 's/18/19/' "$gate/toolchains/BUCK"
  result due/at pass due/night fail | put "$gate/answers/release/due_at_test"
  rm "$gate/answers/release/gone_test"
  put "$gate/answers/broken" <<< gone_test
  new=$(commit "$gate" new)

  printf '#!/usr/bin/env bash\nexit 0\n' | put "$gate/tools/debt.sh"
  silent=$(commit "$gate" silent)
  echo '{"status":"FAIL","findings":[{"rule":"internal-error","severity":"error"}]}' | put "$gate/answers/buckfiles"
  crashed=$(commit "$gate" crashed)
  git -C "$gate" checkout -q "$new"
  head -n 2 "$gate/answers/release/due_at_test" > "$top/cut" && mv "$top/cut" "$gate/answers/release/due_at_test"
  cut=$(commit "$gate" cut)
  git -C "$gate" checkout -q "$new"
  put "$gate/answers/unbuilt" <<< root//lib/ds/due:far_fuzz
  unbuilt=$(commit "$gate" unbuilt)
  git -C "$gate" checkout -q "$new"
  result due/at pass due/night pass | put "$gate/answers/release/due_at_test"
  result due/gone pass | put "$gate/answers/release/gone_test"
  put "$gate/answers/broken" <<< due_program
  program=$(commit "$gate" program)
}
