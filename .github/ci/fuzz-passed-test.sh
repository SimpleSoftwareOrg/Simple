#!/usr/bin/env bash
# .github/ci/fuzz-passed-test.sh: tests for fuzz-passed.sh, fuzz.sh reuse, reporters, fuzz-seconds retention,
# nightly per-target fuzz issues, workflow wiring, and planted faults that must turn each check red.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
n=0 bad=0
ok() { n=$((n + 1)); }
fail() { n=$((n + 1)); bad=1; printf 'fuzz-passed-test: %s\n' "$1"; }
is() { if [ "$2" = "$3" ]; then ok; else fail "$1: got '$3', want '$2'"; fi; }
ne() { if [ "$2" != "$3" ]; then ok; else fail "$1: values stayed equal ('$2')"; fi; }

now="$(date -u +%s)"
old_stamp=$((now - 15 * 86400))
fresh_stamp=$((now - 2 * 86400))
future_stamp=$((now + 2 * 86400))
img="sha256:$(printf 'a%.0s' {1..64})"
img2="sha256:$(printf 'b%.0s' {1..64})"
target="simple//made/up:demo_fuzz"
target2="simple//made/up:other_fuzz"

mkdir -p "$work/bin" "$work/corp" "$work/fx"
echo "bin-v1" > "$work/fx/bin"
echo "script-v1 -seed=1 -runs=\$runs" > "$work/fx/script"
echo "sym-v1" > "$work/fx/sym"
echo "seccomp-v1" > "$work/fx/seccomp"
echo "seed-a" > "$work/corp/a"
echo "seed-b" > "$work/corp/b"
: > "$work/fx/unnamed"
make_given() {
  local out="$1" runs="$2"
  shift 2
  python3 -I -c 'import sys; open(sys.argv[1], "w").write("".join(w + "\0" for w in sys.argv[2:]))' "$out" "$runs" 200000 3300 "$@"
}
make_given "$work/fx/given" 15000 "$work/corp/a" "$work/corp/b"
make_given "$work/fx/given-rev" 15000 "$work/corp/b" "$work/corp/a"
make_given "$work/fx/given-one" 15000 "$work/corp/a"
make_given "$work/fx/given-low" 10000 "$work/corp/a" "$work/corp/b"

key_with() {
  local sh_path="$1" bin="$2" script="$3" given="$4" unnamed="$5" sym="$6" im="$7" kind="$8" seed="$9" tries="${10}" sec="${11}"
  "$sh_path" key "$bin" "$script" "$given" "$unnamed" "$sym" "$im" "$kind" "$seed" "$tries" "$sec"
}
base_key="$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
is "base key is 64 hex" 64 "${#base_key}"
is "reordered corpus gives same key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given-rev" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"

cp "$work/fx/bin" "$work/fx/bin2" && echo "x" >> "$work/fx/bin2"
ne "changed program changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin2" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
cp "$work/corp/a" "$work/corp/a2" && echo "x" >> "$work/corp/a2"
make_given "$work/fx/given-a2" 15000 "$work/corp/a2" "$work/corp/b"
ne "changed input changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given-a2" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
ne "dropped input changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given-one" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
ne "other tries changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 5000 "$work/fx/seccomp")"
ne "other kind changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" long 1 2000 "$work/fx/seccomp")"
ne "other seed changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 2 15000 "$work/fx/seccomp")"
cp "$work/fx/script" "$work/fx/script2" && echo "# change" >> "$work/fx/script2"
ne "changed gate script changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script2" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
cp "$work/fx/sym" "$work/fx/sym2" && echo "x" >> "$work/fx/sym2"
ne "changed symbolizer changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym2" "$img" ordinary 1 15000 "$work/fx/seccomp")"
ne "changed image changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img2" ordinary 1 15000 "$work/fx/seccomp")"
cp "$work/fx/seccomp" "$work/fx/seccomp2" && echo "x" >> "$work/fx/seccomp2"
ne "changed seccomp changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp2")"
echo "stray-seed" > "$work/fx/unnamed1"
if key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed1" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp" > /dev/null 2>&1; then fail "unnamed seed produced a key"; else ok; fi
if key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "bad-img" ordinary 1 15000 "$work/fx/seccomp" > /dev/null 2>&1; then fail "bad image produced a key"; else ok; fi
if key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given-low" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp" > /dev/null 2>&1; then fail "runs < tries produced a key"; else ok; fi

# --- list validation, lookup, join
other_key="$(printf 'c%.0s' {1..64})"
stale_key="$(printf 'd%.0s' {1..64})"
fake_key="$(printf 'e%.0s' {1..64})"
{
  printf '# fuzz-passed v1 run=100 created=%s\n' "$now"
  printf '%s\t%s\t%s\t100\n' "$base_key" "$target" "$fresh_stamp"
  printf '%s\t%s\t%s\t99\n' "$stale_key" "$target2" "$old_stamp"
} > "$work/list.tsv"
is "valid list ok" 0 "$("$here/fuzz-passed.sh" ok "$work/list.tsv" "$now" 2> /dev/null; echo $?)"
is "lookup fresh key" 100 "$("$here/fuzz-passed.sh" lookup "$work/list.tsv" "$base_key" "$now")"
is "lookup stale entry fails" 1 "$("$here/fuzz-passed.sh" lookup "$work/list.tsv" "$stale_key" "$now" 2> /dev/null; echo $?)"
for case_name in badhdr oldhdr futurehdr badhex dupkey crlf extracol; do
  case "$case_name" in
    badhdr) printf '# wrong v2 run=1 created=%s\n' "$now" ;;
    oldhdr) printf '# fuzz-passed v1 run=1 created=%s\n' "$old_stamp" ;;
    futurehdr) printf '# fuzz-passed v1 run=1 created=%s\n' "$future_stamp" ;;
    badhex) printf '# fuzz-passed v1 run=1 created=%s\nnothex\t%s\t%s\t1\n' "$now" "$target" "$now" ;;
    dupkey) printf '# fuzz-passed v1 run=1 created=%s\n%s\t%s\t%s\t1\n%s\t%s\t%s\t2\n' "$now" "$base_key" "$target" "$now" "$base_key" "$target" "$now" ;;
    crlf) printf '# fuzz-passed v1 run=1 created=%s\r\n%s\t%s\t%s\t1\r\n' "$now" "$base_key" "$target" "$now" ;;
    extracol) printf '# fuzz-passed v1 run=1 created=%s\n%s\t%s\t%s\t1\textra\n' "$now" "$base_key" "$target" "$now" ;;
  esac > "$work/bad-$case_name.tsv"
  is "broken list $case_name refused" 1 "$("$here/fuzz-passed.sh" ok "$work/bad-$case_name.tsv" "$now" 2> /dev/null; echo $?)"
done

{
  printf 'used\t%s\t%s\t999\n' "$base_key" "$target"
  printf 'used\t%s\t%s\t999\n' "$fake_key" "$target2"
  printf 'new\t%s\t%s\t777\n' "$other_key" "$target2"
  printf 'garbage line\n'
} > "$work/shard.passed"
"$here/fuzz-passed.sh" join "$work/list.tsv" "$work/joined.tsv" 200 "$now" "$work/shard.passed" > /dev/null
is "used entry stays with refreshed time and original run" "$base_key	$target	$now	100" "$(grep "^$base_key	" "$work/joined.tsv")"
is "new entry gets writer run id" "$other_key	$target2	$now	200" "$(grep "^$other_key	" "$work/joined.tsv")"
is "untrusted used key dropped" 0 "$(grep -c "^$fake_key	" "$work/joined.tsv" || true)"
is "stale entry pruned" 0 "$(grep -c "^$stale_key	" "$work/joined.tsv" || true)"

# --- fetch with stand-in gh
mkdir -p "$work/hub"
cat > "$work/bin/gh" << 'GH'
#!/usr/bin/env bash
case "$2" in
  *artifacts\?name=fuzz-passed*) [ -f "$HUB/artifacts" ] && jq -r "$4" "$HUB/artifacts" ;;
  */actions/runs/*) [ -f "$HUB/run-${2##*/}" ] && jq -r "$4" "$HUB/run-${2##*/}" ;;
  */compare/*) key="${2##*/}"; key="${key%...main}"; [ -f "$HUB/cmp-$key" ] && jq -r "$4" "$HUB/cmp-$key" ;;
  https://zip/*) cat "$HUB/${2##*/}" 2> /dev/null ;;
  *) echo "unexpected gh $*" >&2; exit 1 ;;
esac
GH
chmod +x "$work/bin/gh"
cp "$work/bin/gh" "$work/bin/gh-art"
export PATH="$work/bin:$PATH" GITHUB_REPOSITORY=o/r HUB="$work/hub"
zip_list() { python3 -I -c 'import sys, zipfile; zipfile.ZipFile(sys.argv[1], "w").writestr("fuzz-passed.tsv", open(sys.argv[2]).read())' "$work/hub/$1" "$2"; }
iso_now="$(date -u -d "@$now" +%Y-%m-%dT%H:%M:%SZ)"
iso_old="$(date -u -d "@$old_stamp" +%Y-%m-%dT%H:%M:%SZ)"
art() { printf '{"expired":%s,"created_at":"%s","archive_download_url":"https://zip/%s","workflow_run":{"id":%s,"head_branch":"%s","head_sha":"%s","repository_id":1,"head_repository_id":%s}}\n' "$1" "$2" "$3" "$4" "$5" "$6" "$7"; }
zip_list good "$work/list.tsv"
echo "broken" > "$work/hub/torn"
zip_list oldlist "$work/bad-oldhdr.tsv"
echo '{"conclusion":"success"}' > "$work/hub/run-10"
echo '{"conclusion":"failure"}' > "$work/hub/run-11"
echo '{"status":"ahead"}' > "$work/hub/cmp-aaa"
echo '{"status":"diverged"}' > "$work/hub/cmp-bbb"
{
  art false "$iso_now" good 20 "task/other" "aaa" 1
  art false "$iso_now" good 21 "gh-readonly-queue/wave5/pr-1-aaa" "aaa" 1
  art false "$iso_now" good 22 "main" "aaa" 2
  art true "$iso_now" good 23 "main" "aaa" 1
  art false "$iso_old" good 24 "main" "aaa" 1
  art false "$iso_now" good 11 "gh-readonly-queue/main/pr-1-aaa" "aaa" 1
  art false "$iso_now" good 10 "gh-readonly-queue/main/pr-1-bbb" "bbb" 1
  art false "$iso_now" torn 25 "main" "aaa" 1
  art false "$iso_now" oldlist 26 "main" "aaa" 1
} | jq -s '{artifacts: .}' > "$work/hub/artifacts"
"$here/fuzz-passed.sh" fetch "$work/fetched.tsv" "$now" > /dev/null
is "foreign, fork, expired, old, red-queue, diverged and broken lists give empty" 0 "$(wc -c < "$work/fetched.tsv")"
{
  art false "$iso_now" good 10 "gh-readonly-queue/main/pr-1-aaa" "aaa" 1
} | jq -s '{artifacts: .}' > "$work/hub/artifacts"
"$here/fuzz-passed.sh" fetch "$work/fetched.tsv" "$now" > /dev/null
is "green merge group on main accepted" 100 "$("$here/fuzz-passed.sh" lookup "$work/fetched.tsv" "$base_key" "$now")"

# --- fuzz.sh end-to-end with stub buck2
make_fuzz_env() {
  local root="$1"
  mkdir -p "$root/gate/tools" "$root/.github/ci/worker-image" "$root/buck-out/v2/art/toolchains/t/__llvm__/tree/bin" "$root/seeds"
  echo "$img" > "$root/.github/ci/worker-image/image.id"
  cp "$work/fx/seccomp" "$root/.github/ci/fuzz-seccomp.json"
  cp "$work/fx/sym" "$root/buck-out/v2/art/toolchains/t/__llvm__/tree/bin/llvm-symbolizer"
  echo "seed-a" > "$root/seeds/a"
  cat > "$root/gate/tools/buck2" << 'BSTUB'
#!/usr/bin/env bash
if [ "$1" = build ]; then
  printf '%s\n' "$@" >> build.calls
  for tok in "$@"; do
    case "$tok" in simple//*) awk -v target="$tok" '$1 == target' listing || true ;; esac
  done
elif [ "$1" = uquery ]; then
  cat attributes
fi
BSTUB
  chmod 755 "$root/gate/tools/buck2"
  : > "$root/listing"
  : > "$root/build.calls"
  for spec in "pass_t:0" "fail_t:77" "chg_t:0" "cut_t:0"; do
    IFS=: read -r nm rc <<< "$spec"
    mkdir -p "$root/$nm"
    echo "bin-$nm" > "$root/$nm/bin"
    chmod 755 "$root/$nm/bin"
    echo "ok" > "$root/$nm/needed"
    echo "quiet" > "$root/$nm/report.txt"
    echo "pass" > "$root/$nm/verdict"
    echo '{"budget":15000,"runs_done":15000}' > "$root/$nm/stats.json"
    [ "$rc" = 0 ] || { echo "fail rc=$rc" > "$root/$nm/verdict"; echo "boom" > "$root/$nm/crash"; }
    cat > "$root/$nm/run.sh" << RSCRIPT
#!/bin/sh
# -seed=1 and -seed=1 
echo "ran" >> "$root/$nm/ran"
echo "report" > "\$2"
echo "pass" > "\$4"
[ "$rc" = 0 ] || { echo "fail rc=$rc" > "\$4"; echo "boom" > "\$3"; }
echo "{\"budget\":\$8,\"runs_done\":\$8}" > "\$5"
RSCRIPT
    {
      echo "simple//made/up:$nm $root/$nm/report.txt"
      echo "simple//made/up:${nm}__bin $root/$nm/bin"
      echo "simple//made/up:$nm[script] $root/$nm/run.sh"
      echo "simple//made/up:$nm[needed] $root/$nm/needed"
    } >> "$root/listing"
  done
  cat > "$root/attributes" << ATTR
{
  "simple//made/up:pass_t": {"corpus": ["simple//seeds/a"], "runs": 15000, "seconds": 600, "tier_runs": 200000, "unnamed_seeds": []},
  "simple//made/up:fail_t": {"corpus": ["simple//seeds/a"], "runs": 15000, "seconds": 600, "tier_runs": 200000, "unnamed_seeds": []},
  "simple//made/up:chg_t": {"corpus": ["simple//seeds/a"], "runs": 15000, "seconds": 600, "tier_runs": 200000, "unnamed_seeds": []},
  "simple//made/up:cut_t": {"corpus": ["simple//seeds/a"], "runs": 15000, "seconds": 600, "tier_runs": 200000, "unnamed_seeds": []}
}
ATTR
}
fe="$work/fenv"
make_fuzz_env "$fe"
python3 -I -c 'import sys; open(sys.argv[1], "w").write("".join(w + "\0" for w in sys.argv[2:]))' "$fe/pgiven" 15000 200000 600 "$fe/seeds/a"
: > "$fe/punnamed"
pass_key="$(key_with "$here/fuzz-passed.sh" "$fe/pass_t/bin" "$fe/pass_t/run.sh" "$fe/pgiven" "$fe/punnamed" "$fe/buck-out/v2/art/toolchains/t/__llvm__/tree/bin/llvm-symbolizer" "$img" ordinary 1 15000 "$fe/.github/ci/fuzz-seccomp.json")"
chg_key="$(key_with "$here/fuzz-passed.sh" "$fe/chg_t/bin" "$fe/chg_t/run.sh" "$fe/pgiven" "$fe/punnamed" "$fe/buck-out/v2/art/toolchains/t/__llvm__/tree/bin/llvm-symbolizer" "$img" ordinary 1 15000 "$fe/.github/ci/fuzz-seccomp.json")"
{
  printf '# fuzz-passed v1 run=555 created=%s\n' "$now"
  printf '%s\tsimple//made/up:pass_t\t%s\t555\n' "$pass_key" "$now"
  printf '%s\tsimple//made/up:chg_t\t%s\t555\n' "$chg_key" "$now"
} > "$fe/passed.tsv"
echo "changed-bin" > "$fe/chg_t/bin"
code=0
(cd "$fe" && FUZZ_RUNS=15000 FUZZ_PASSED="$fe/passed.tsv" GITHUB_RUN_ID=600 "$here/fuzz.sh" "$fe/out" simple//made/up:pass_t simple//made/up:fail_t simple//made/up:chg_t simple//made/up:cut_t=1@5000) > "$fe/log" 2>&1 || code=$?
is "red beside passed-before exits 1" 1 "$code"
is "passed_t marked passed before" 1 "$(grep -c '^simple//made/up:pass_t	1	passed before (run 555)	ordinary	15000$' "$fe/out.verdicts" || true)"
is "passed_t not in phase-2 build" 0 "$(grep -cx 'simple//made/up:pass_t' "$fe/build.calls" || true)"
is "changed target still ran" 1 "$(grep -cx 'simple//made/up:chg_t' "$fe/build.calls" || true)"
is "cut pass does not enter out.passed" 0 "$(grep -c 'simple//made/up:cut_t' "$fe/out.passed" || true)"
is "used entry recorded in out.passed" 1 "$(grep -c "^used	$pass_key	simple//made/up:pass_t	555$" "$fe/out.passed" || true)"
is "log counts passed before apart" 1 "$(grep -c '1 passed before, 1 failed' "$fe/log" || true)"

# nightly ignores FUZZ_PASSED
: > "$fe/build.calls"
code=0
(cd "$fe" && FUZZ_RUNS=15000 FUZZ_NAMES_ONLY=1 FUZZ_PASSED="$fe/passed.tsv" "$here/fuzz.sh" "$fe/night" simple//made/up:pass_t=20261231) > "$fe/night.log" 2>&1 || code=$?
is "nightly exits 0" 0 "$code"
is "nightly writes no out.passed" 0 "$(wc -c < "$fe/night.passed")"
is "nightly never reports passed before" 0 "$(grep -c 'passed before' "$fe/night.verdicts" || true)"
is "nightly ran with date seed" 1 "$(grep -c '^simple//made/up:pass_t	20261231	pass	ordinary	15000$' "$fe/night.verdicts" || true)"

# --- fuzz-report.sh, green.sh, gate-record, compare.sh, fuzz-seconds.sh
{
  printf 'simple//a:p\t1\tpassed before (run 555)\tordinary\t15000\n'
  printf 'simple//a:p\t1\tpass\tlong\t2000\n'
  printf 'simple//a:bad\t1\tpassed before\tordinary\t15000\n'
} > "$work/rep.verdicts"
cp "$fe/out.passed" "$work/rep.passed"
"$here/fuzz-report.sh" "$work/rep" "$work/rep.d" 1 simple//a:p=1 simple//a:p=1@2000+long simple//a:bad=1
is "fuzz-report keeps passed before out of red and flags malformed" "simple//a:bad" "$(cat "$work/rep.d/fuzz-1.red")"
is "fuzz-report writes reused count" 1 "$(cat "$work/rep.d/fuzz-1.reused")"
is "fuzz-report copies passed file" 1 "$([ -s "$work/rep.d/fuzz-1.passed" ] && echo 1 || echo 0)"
"$here/green.sh" "$work/rep.d" /dev/null '{"fuzz":{"result":"success"}}' > "$work/green.log"
is "green.sh prints passed before count" 1 "$(grep -c '^fuzz: 1 passed before$' "$work/green.log" || true)"
python3 -I - "$here/gate-record" "$work/rep.verdicts" << 'GR' || fail "gate-record mishandled passed before"
import importlib.machinery, importlib.util, sys
loader = importlib.machinery.SourceFileLoader("gr", sys.argv[1])
mod = importlib.util.module_from_spec(importlib.util.spec_from_loader("gr", loader))
loader.exec_module(mod)
rows = [r for _, r in mod.ci_verdicts(sys.argv[2]) if r["target"] == "simple//a:p" and r["kind"] == "ordinary"]
assert len(rows) == 1 and rows[0]["verdict"] == "passed before (run 555)" and rows[0]["passed_before"] == 555 and "report" not in rows[0]
GR
ok

# compare.sh
mkdir -p "$work/cmp/out/before" "$work/cmp/out/after" "$work/cmp/gates/old" "$work/cmp/gates/new" "$work/cmp/gates/debt" "$work/cmp/trees/after/tools/debt"
: > "$work/cmp/trees/after/tools/debt/baseline.tsv"
echo 0 > "$work/cmp/out/before/random.code"; echo 0 > "$work/cmp/out/after/random.code"
echo 0 > "$work/cmp/out/before/fuzz-names.code"; echo 0 > "$work/cmp/out/after/fuzz-names.code"
printf 'simple//a:p\nsimple//a:q\n' > "$work/cmp/out/before/random.log"
cp "$work/cmp/out/before/random.log" "$work/cmp/out/after/random.log"
printf 'simple//a:p\n' > "$work/cmp/out/before/fuzz-names.log"
cp "$work/cmp/out/before/fuzz-names.log" "$work/cmp/out/after/fuzz-names.log"
printf 'simple//a:p\t1\tpass\tordinary\t15000\n' > "$work/cmp/out/before/random.verdicts"
printf 'simple//a:p\t1\tpassed before (run 555)\tordinary\t15000\n' > "$work/cmp/out/after/random.verdicts"
echo 'name = "x"' > "$work/cmp/gates/old/toolchains_dummy"; mkdir -p "$work/cmp/gates/old/rules" "$work/cmp/gates/old/toolchains" "$work/cmp/gates/old/tools"
mkdir -p "$work/cmp/gates/new/rules" "$work/cmp/gates/new/toolchains" "$work/cmp/gates/new/tools"
echo '"-Wall"' > "$work/cmp/gates/old/rules/c.bzl"; : > "$work/cmp/gates/old/toolchains/BUCK"; : > "$work/cmp/gates/old/tools/buck2.version"
echo '"-Wall"' > "$work/cmp/gates/new/rules/c.bzl"; : > "$work/cmp/gates/new/toolchains/BUCK"; : > "$work/cmp/gates/new/tools/buck2.version"
"$here/../../tools/gatetrial/compare.sh" "$work/cmp" 1 "" > /dev/null || true
is "compare.sh ran random" "ran" "$(cat "$work/cmp/out/after/random.word")"
is "compare.sh counts passed before apart, not as finding" "0" "$(awk -F'\t' '$1 == "random" && $2 == "all" { print $4 }' "$work/cmp/table.tsv")"
is "compare.sh writes random.passed-before" "1" "$(cat "$work/cmp/out/after/random.passed-before")"

# fuzz-seconds.sh keeps skipped program's seconds
printf '# mix ordinary=15000 long=2000\nsimple//a:kept\t42.0\nsimple//a:ran\t10.0\n' > "$work/sec.old"
printf '# mix ordinary=15000 long=2000\nsimple//a:ran\t20.0\n' > "$work/sec.new"
"$here/fuzz-seconds.sh" join "$work/sec.old" "$work/sec.out" "$work/sec.new" > /dev/null
is "skipped program keeps old seconds" "simple//a:kept	42.0" "$(grep '^simple//a:kept	' "$work/sec.out")"

# --- nightly per-target fuzz issue (main-red.sh)
mkdir -p "$work/repo" "$work/nhub" "$work/nrep/report-fuzz-1"
(
  cd "$work/repo" && git init -q -b main . && git config user.name t && git config user.email t@localhost
  echo 1 > a && git add a && git commit -qm base
)
sha1="$(git -C "$work/repo" rev-parse HEAD)"
cat > "$work/bin/gh-red" << 'RGH'
#!/usr/bin/env bash
of() { while [ $# -gt 1 ]; do [ "$1" != "$OPT" ] || { printf '%s\n' "$2"; return; }; shift; done; }
opt() { OPT="$1" of "${args[@]}"; }
args=("$@")
filtered() { local q; q="$(opt --jq)"; if [ -n "$q" ]; then jq -r "$q"; else cat; fi; }
case "$1 $2" in
  "api "*runs\?event=*) echo '{"workflow_runs":[]}' ;;
  "api "*/jobs\?*) echo '{"jobs":[{"name":"fuzz 1","conclusion":"failure","steps":[{"name":"Fuzz smoke, shard 1","conclusion":"failure"}]}]}' ;;
  "run download") mkdir -p "$(opt -D)" && cp -r "$NREP/." "$(opt -D)" ;;
  "issue list") for f in "$NHUB"/open-*; do [ -f "$f" ] && jq -n --argjson number "${f##*-}" --rawfile body "$NHUB/issue-${f##*-}" --rawfile title "$NHUB/title-${f##*-}" '{number: $number, body: $body, title: $title}'; done | jq -s . | filtered ;;
  "issue create") num=$(($(find "$NHUB" -name 'issue-*' | wc -l) + 1)); cp "$(opt --body-file)" "$NHUB/issue-$num"; touch "$NHUB/open-$num"; opt --title > "$NHUB/title-$num"; opt --label > "$NHUB/label-$num" ;;
  "issue edit") cp "$(opt --body-file)" "$NHUB/issue-$3"; opt --title > "$NHUB/title-$3" ;;
  "issue comment") opt --body >> "$NHUB/comments-$3" ;;
  "issue close") rm "$NHUB/open-$3"; opt --comment >> "$NHUB/comments-$3" ;;
  "label create") : ;;
  *) echo "unexpected gh $*" >&2; exit 1 ;;
esac
RGH
chmod +x "$work/bin/gh-red"
ln -sf "$work/bin/gh-red" "$work/bin/gh"
printf 'simple//made/up:night_fuzz\n' > "$work/nrep/report-fuzz-1/fuzz-1.red"
printf '3\n' > "$work/nrep/report-fuzz-1/fuzz-1.reused"
run_red() {
  (cd "$work/repo" && NHUB="$work/nhub" NREP="$work/nrep" GREEN="$1" EVENT="$2" REF=refs/heads/main SHA="$sha1" RUN="$3" ATTEMPT=1 RED_WAIT=0 GITHUB_SERVER_URL=https://hub \
    "$here/main-red.sh" find "$work/ndir" > "$work/nlog" && NHUB="$work/nhub" NREP="$work/nrep" GREEN="$1" EVENT="$2" REF=refs/heads/main SHA="$sha1" RUN="$3" ATTEMPT=1 RED_WAIT=0 GITHUB_SERVER_URL=https://hub \
    "$here/main-red.sh" write "$work/ndir" >> "$work/nlog")
}
run_red failure schedule 101
is "nightly opens main:red and fuzz:nightly" 2 "$(find "$work/nhub" -name 'open-*' | wc -l)"
fnum="$(grep -l 'fuzz:nightly' "$work/nhub"/label-* | head -n 1 | sed 's/.*-//')"
is "nightly fuzz issue title names target only" "Nightly fuzz failed: simple//made/up:night_fuzz" "$(cat "$work/nhub/title-$fnum")"
is "nightly fuzz issue omits seed and input" 0 "$(grep -Eci 'seed=|crash|rc=|reproducer|202612' "$work/nhub/issue-$fnum" || true)"
is "main-red counts reused apart" 1 "$(grep -c '3 passed before' "$work/nlog" || true)"
run_red failure schedule 102
is "second night comments without duplicate issue" 2 "$(find "$work/nhub" -name 'open-*' | wc -l)"
is "second night added comment" 1 "$(grep -c 'Still red on nightly run' "$work/nhub/comments-$fnum" || true)"
run_red success schedule 103
is "green night leaves fuzz:nightly open" 1 "$([ -f "$work/nhub/open-$fnum" ] && echo 1 || echo 0)"

# --- workflow assertions
python3 - "$here/../workflows/ci.yml" << 'PY' || fail "ci.yml invariants failed"
import pathlib, sys, yaml
ci = yaml.safe_load(pathlib.Path(sys.argv[1]).read_text())
jobs = ci["jobs"]
fp = jobs["fuzz-passed"]
assert fp["permissions"] == {"contents": "read", "actions": "read"}, fp["permissions"]
assert "fuzz-passed" not in jobs["ci-green"]["needs"]
assert "ci-green" in fp["needs"] and "fuzz" in fp["needs"]
assert "schedule" in fp["if"] and "nightly" in fp["if"]
assert not any("fuzz.sh" in s.get("run", "") or "in-image.sh" in s.get("run", "") for s in fp["steps"])
assert jobs["fuzz"]["permissions"] == {"contents": "read", "actions": "read"}
fuzz_step = next(s for s in jobs["fuzz"]["steps"] if s.get("name", "").startswith("Fuzz smoke"))
assert "GH_TOKEN" not in fuzz_step.get("env", {})
assert "schedule" in fuzz_step["env"]["FUZZ_PASSED"] and "''" in fuzz_step["env"]["FUZZ_PASSED"]
writers = {k for k, v in jobs.items() if (v.get("permissions") or {}).get("issues") == "write"}
assert writers == {"main-red", "deploy", "deploy-again", "deploy-fallback"}, writers
PY
ok

# --- planted faults: each mutated copy must be detected by our checks
plant() {
  local name="$1" src="$2" pat="$3" rep="$4"
  cp "$src" "$work/mutant.sh" && chmod +x "$work/mutant.sh"
  python3 -I -c 'import sys; p, a, b = sys.argv[1:4]; s = open(p).read(); assert a in s, a; open(p, "w").write(s.replace(a, b, 1))' "$work/mutant.sh" "$pat" "$rep"
}
plant "drop-bin" "$here/fuzz-passed.sh" 'bin_h="$(sha_of "$bin")"' 'bin_h="FIXED"'
mbase="$(key_with "$work/mutant.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
is "planted fault: drop bin stops detecting change" "$mbase" "$(key_with "$work/mutant.sh" "$work/fx/bin2" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
plant "drop-corp" "$here/fuzz-passed.sh" 'printf '\''%s'\'' "$manifest"' 'true'
mbase="$(key_with "$work/mutant.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
is "planted fault: drop corpus stops detecting change" "$mbase" "$(key_with "$work/mutant.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given-a2" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
plant "drop-tries" "$here/fuzz-passed.sh" 'tries="$9"' 'tries=15000'
mbase="$(key_with "$work/mutant.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
is "planted fault: drop tries stops detecting change" "$mbase" "$(key_with "$work/mutant.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 5000 "$work/fx/seccomp")"
plant "ok-always" "$here/fuzz-passed.sh" 'fresh "$created" "$now" || return 1' 'true'
is "planted fault: stale header accepted" 0 "$("$work/mutant.sh" ok "$work/bad-oldhdr.tsv" "$now" 2> /dev/null; echo $?)"
plant "report-red" "$here/fuzz-report.sh" '&& $3 !~ /^passed before \(run [1-9][0-9]*\)$/' ''
"$work/mutant.sh" "$work/rep" "$work/rep.m" 1 simple//a:p=1 simple//a:p=1@2000+long simple//a:bad=1
is "planted fault: fuzz-report marks passed before red" 1 "$(grep -cx 'simple//a:p' "$work/rep.m/fuzz-1.red" || true)"
plant "sec-drop" "$here/fuzz-seconds.sh" 'for (target in old) if (!(target in now)) print target "\t" old[target]' ''
"$work/mutant.sh" join "$work/sec.old" "$work/sec.mut" "$work/sec.new" > /dev/null
is "planted fault: fuzz-seconds drops skipped target" 0 "$(grep -c '^simple//a:kept	' "$work/sec.mut" || true)"
ln -sf "$work/bin/gh-art" "$work/bin/gh"
plant "foreign-ok" "$here/fuzz-passed.sh" '.workflow_run.head_branch == "main" or ((.workflow_run.head_branch // "") | startswith("gh-readonly-queue/main/"))' 'true'
printf '[%s]\n' "$(art false "$iso_now" good 20 "task/other" "aaa" 1)" | jq '{artifacts: .}' > "$work/hub/artifacts"
"$work/mutant.sh" fetch "$work/mut-fetched.tsv" "$now" > /dev/null
is "planted fault: foreign branch accepted" 1 "$([ -s "$work/mut-fetched.tsv" ] && echo 1 || echo 0)"
plant "night-skip" "$here/fuzz.sh" '[ -z "${FUZZ_NAMES_ONLY:-}" ] && [ -n "${FUZZ_PASSED:-}" ]' '[ -n "${FUZZ_PASSED:-}" ]'
mkdir -p "$work/mutbin"
cp "$work/mutant.sh" "$work/mutbin/fuzz.sh" && chmod +x "$work/mutbin/fuzz.sh"
ln -sf "$here/fuzz-passed.sh" "$here/downloads.sh" "$work/mutbin/"
(cd "$fe" && FUZZ_RUNS=15000 FUZZ_NAMES_ONLY=1 FUZZ_PASSED="$fe/passed.tsv" "$work/mutbin/fuzz.sh" "$fe/mnight" simple//made/up:pass_t) > /dev/null 2>&1 || true
is "planted fault: nightly skips via fuzz-passed" 1 "$(grep -c 'passed before' "$fe/mnight.verdicts" || true)"
ln -sf "$work/bin/gh-red" "$work/bin/gh"
plant "night-close" "$here/main-red.sh" 'echo "main-red: closed issue #$number"' 'echo "main-red: closed issue #$number"'
python3 -I -c '
import sys
p = sys.argv[1]
s = open(p).read()
s = s.replace("if [ \"$verdict\" = green ]; then", "if [ \"$verdict\" = green ]; then rm -f \"$NHUB\"/open-*;", 1)
open(p, "w").write(s)
' "$work/mutant.sh"
ln -sf "$here/full-runs.sh" "$work/mutbin/"
cp "$work/mutant.sh" "$work/mutbin/main-red.sh" && chmod +x "$work/mutbin/main-red.sh"
(cd "$work/repo" && NHUB="$work/nhub" NREP="$work/nrep" GREEN=success EVENT=schedule REF=refs/heads/main SHA="$sha1" RUN=104 ATTEMPT=1 RED_WAIT=0 GITHUB_SERVER_URL=https://hub \
  "$work/mutbin/main-red.sh" find "$work/ndir" > /dev/null && NHUB="$work/nhub" NREP="$work/nrep" GREEN=success EVENT=schedule REF=refs/heads/main SHA="$sha1" RUN=104 ATTEMPT=1 RED_WAIT=0 GITHUB_SERVER_URL=https://hub \
  "$work/mutbin/main-red.sh" write "$work/ndir" > /dev/null)
is "planted fault: green night closes fuzz:nightly" 0 "$([ -f "$work/nhub/open-$fnum" ] && echo 1 || echo 0)"

[ "$bad" = 0 ] || exit 1
echo "fuzz-passed-test: $n of $n cases ok"