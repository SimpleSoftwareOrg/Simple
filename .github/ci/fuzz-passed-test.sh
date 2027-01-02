#!/usr/bin/env bash
# .github/ci/fuzz-passed-test.sh: tests for fuzz-passed.sh, fuzz.sh reuse, reporters, fuzz-seconds retention,
# nightly per-target fuzz issues, workflow wiring, and planted faults that must turn each check red.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
export TESTTIME_UNTIL="$here/../../tools/testtime/until.sh"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
n=0 bad=0
ok() { n=$((n + 1)); }
fail() { n=$((n + 1)); bad=1; printf 'fuzz-passed-test: %s\n' "$1"; }
is() { if [ "$2" = "$3" ]; then ok; else fail "$1: got '$3', want '$2'"; fi; }
ne() { if [ "$2" != "$3" ]; then ok; else fail "$1: values stayed equal ('$2')"; fi; }

now=1767225600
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
echo "#!/bin/sh" > "$work/fx/fuzz.sh"
echo "seed-a" > "$work/corp/a"
echo "seed-b" > "$work/corp/b"
: > "$work/fx/unnamed"
other() { # other FILE OLD NEW: the first OLD of the file becomes NEW
  local text
  text="$(cat "$1"; echo x)" && text="${text%x}"
  [[ "$text" == *"$2"* ]] || { fail "'$2' does not stand in $1"; return; }
  printf '%s' "${text%%"$2"*}$3${text#*"$2"}" > "$1"
}
make_given() {
  local out="$1" runs="$2" tier="$3" secs="$4"
  shift 4
  printf '%s\0' "$runs" "$tier" "$secs" "$@" > "$out"
}
make_given "$work/fx/given" 15000 200000 3300 "$work/corp/a" "$work/corp/b"
make_given "$work/fx/given-rev" 15000 200000 3300 "$work/corp/b" "$work/corp/a"
make_given "$work/fx/given-one" 15000 200000 3300 "$work/corp/a"
make_given "$work/fx/given-low" 10000 200000 3300 "$work/corp/a" "$work/corp/b"
make_given "$work/fx/given-tier" 15000 300000 3300 "$work/corp/a" "$work/corp/b"
make_given "$work/fx/given-secs" 15000 200000 600 "$work/corp/a" "$work/corp/b"

key_with() {
  local sh_path="$1" bin="$2" script="$3" given="$4" unnamed="$5" sym="$6" im="$7" kind="$8" seed="$9" tries="${10}" sec="${11}" fsh="${12:-$work/fx/fuzz.sh}"
  "$sh_path" key "$bin" "$script" "$given" "$unnamed" "$sym" "$im" "$kind" "$seed" "$tries" "$sec" "$fsh"
}
base_key="$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
is "base key is 64 hex" 64 "${#base_key}"
is "reordered corpus gives same key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given-rev" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
ne "changed tier_runs changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given-tier" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
ne "changed seconds changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given-secs" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
cp "$work/fx/fuzz.sh" "$work/fx/fuzz2.sh" && echo "# change" >> "$work/fx/fuzz2.sh"
ne "changed fuzz.sh changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp" "$work/fx/fuzz2.sh")"
is "key head is v2" 1 "$(grep -c '^    printf '\''fuzz-passed-key-v2\\n' "$here/fuzz-passed.sh" || true)"

cp "$work/fx/bin" "$work/fx/bin2" && echo "x" >> "$work/fx/bin2"
ne "changed program changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin2" "$work/fx/script" "$work/fx/given" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
cp "$work/corp/a" "$work/corp/a2" && echo "x" >> "$work/corp/a2"
make_given "$work/fx/given-a2" 15000 200000 3300 "$work/corp/a2" "$work/corp/b"
ne "changed input changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given-a2" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
ne "dropped input changes key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given-one" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
make_given "$work/fx/given-runs" 20000 200000 3300 "$work/corp/a" "$work/corp/b"
ne "other runs of the target alone change the key" "$base_key" "$(key_with "$here/fuzz-passed.sh" "$work/fx/bin" "$work/fx/script" "$work/fx/given-runs" "$work/fx/unnamed" "$work/fx/sym" "$img" ordinary 1 15000 "$work/fx/seccomp")"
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
for case_name in badhdr oldhdr futurehdr badhex dupkey crlf extracol badrun; do
  case "$case_name" in
    badhdr) printf '# wrong v2 run=1 created=%s\n' "$now" ;;
    oldhdr) printf '# fuzz-passed v1 run=1 created=%s\n' "$old_stamp" ;;
    futurehdr) printf '# fuzz-passed v1 run=1 created=%s\n' "$future_stamp" ;;
    badhex) printf '# fuzz-passed v1 run=1 created=%s\nnothex\t%s\t%s\t1\n' "$now" "$target" "$now" ;;
    dupkey) printf '# fuzz-passed v1 run=1 created=%s\n%s\t%s\t%s\t1\n%s\t%s\t%s\t2\n' "$now" "$base_key" "$target" "$now" "$base_key" "$target" "$now" ;;
    crlf) printf '# fuzz-passed v1 run=1 created=%s\r\n%s\t%s\t%s\t1\r\n' "$now" "$base_key" "$target" "$now" ;;
    extracol) printf '# fuzz-passed v1 run=1 created=%s\n%s\t%s\t%s\t1\textra\n' "$now" "$base_key" "$target" "$now" ;;
    badrun) printf '# fuzz-passed v1 run=1 created=%s\n%s\t%s\t%s\tabc\n' "$now" "$base_key" "$target" "$now" ;;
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
printf 'used\t%s\t%s\t100\n' "$base_key" "$target" > "$work/j-used"
printf 'new\t%s\t%s\t200\n' "$base_key" "$target2" > "$work/j-new"
"$here/fuzz-passed.sh" join "$work/list.tsv" "$work/j-un.tsv" 200 "$now" "$work/j-used" "$work/j-new" > /dev/null
"$here/fuzz-passed.sh" join "$work/list.tsv" "$work/j-nu.tsv" 200 "$now" "$work/j-new" "$work/j-used" > /dev/null
is "used then new keeps writer run id and new target" "$base_key	$target2	$now	200" "$(grep "^$base_key	" "$work/j-un.tsv")"
is "new then used keeps writer run id and new target" "$base_key	$target2	$now	200" "$(grep "^$base_key	" "$work/j-nu.tsv")"

# --- fetch with stand-in gh and timeout recorder
mkdir -p "$work/hub"
real_timeout="$(command -v timeout)"
real_unzip="$(command -v unzip)"
cat > "$work/bin/timeout" << TO
#!/usr/bin/env bash
[ -z "\${TO_LOG:-}" ] || echo "\$1" >> "\$TO_LOG"
exec "$real_timeout" "\$@"
TO
cat > "$work/bin/unzip" << UZ
#!/usr/bin/env bash
[ -z "\${UNZIP_TAKES:-}" ] || echo "\$UNZIP_TAKES" > "\$CLOCK"
exec "$real_unzip" "\$@"
UZ
cat > "$work/bin/gh" << 'GH'
#!/usr/bin/env bash
[ -z "${GH_LOG:-}" ] || echo "$*" >> "$GH_LOG"
case "$2" in
  *artifacts\?name=fuzz-passed*) [ -f "$HUB/artifacts" ] && jq -r "$4" "$HUB/artifacts" ;;
  */actions/runs/*) [ -f "$HUB/run-${2##*/}" ] && cat "$HUB/run-${2##*/}" ;;
  */compare/*) key="${2##*/}"; key="${key%...main}"; [ -f "$HUB/cmp-$key" ] && jq -r "$4" "$HUB/cmp-$key" ;;
  https://zip/*) cat "$HUB/${2##*/}" 2> /dev/null ;;
  *) echo "unexpected gh $*" >&2; exit 1 ;;
esac
GH
chmod +x "$work/bin/gh" "$work/bin/timeout" "$work/bin/unzip"
cp "$work/bin/gh" "$work/bin/gh-art"
real_date="$(command -v date)"
cat > "$work/bin/date" << DT
#!/usr/bin/env bash
if [ "\$*" = "-u +%s" ]; then
  echo "$now"
  exit 0
fi
exec "$real_date" "\$@"
DT
chmod +x "$work/bin/date"
export PATH="$work/bin:$PATH" GITHUB_REPOSITORY=o/r HUB="$work/hub" TO_LOG="$work/to.log"
: > "$TO_LOG"
zip_list() { "$here/zip-one.sh" "$work/hub/$1" fuzz-passed.tsv < "$2"; }
iso_now="$(date -u -d "@$now" +%Y-%m-%dT%H:%M:%SZ)"
iso_old="$(date -u -d "@$old_stamp" +%Y-%m-%dT%H:%M:%SZ)"
art() { printf '{"name":"%s","expired":%s,"created_at":"%s","archive_download_url":%s,"workflow_run":{"id":%s,"head_branch":"%s","head_sha":"%s","repository_id":%s,"head_repository_id":%s}}\n' "${9:-fuzz-passed}" "$1" "$2" "$([ "$3" = null ] && echo null || printf '"https://zip/%s"' "$3")" "$4" "$5" "$6" "$7" "${8:-$7}"; }
mkrun() { printf '{"path":"%s","status":"%s","conclusion":"%s","event":"%s","head_branch":"%s","head_sha":"%s","repository":{"id":%s},"head_repository":{"id":%s}}\n' "$1" "$2" "$3" "$4" "$5" "$6" "$7" "$8"; }
zip_list good "$work/list.tsv"
echo "broken" > "$work/hub/torn"
zip_list oldlist "$work/bad-oldhdr.tsv"
mkrun ".github/workflows/ci.yml" completed success merge_group "gh-readonly-queue/main/pr-1-aaa" "aaa" 1 1 > "$work/hub/run-10"
mkrun ".github/workflows/ci.yml" completed failure merge_group "gh-readonly-queue/main/pr-1-aaa" "aaa" 1 1 > "$work/hub/run-11"
mkrun ".github/workflows/ci.yml" completed success merge_group "gh-readonly-queue/main/pr-1-bbb" "bbb" 1 1 > "$work/hub/run-12"
mkrun ".github/workflows/ci.yml" completed failure push main "aaa" 1 1 > "$work/hub/run-13"
mkrun ".github/workflows/ci.yml" in_progress null push main "aaa" 1 1 > "$work/hub/run-14"
mkrun ".github/workflows/ci.yml" completed success schedule main "aaa" 1 1 > "$work/hub/run-15"
mkrun ".github/workflows/other.yml" completed success push main "aaa" 1 1 > "$work/hub/run-16"
mkrun ".github/workflows/ci.yml" completed success push main "aaa" null null > "$work/hub/run-17"
mkrun ".github/workflows/ci.yml" completed success workflow_dispatch "gh-readonly-queue/main/pr-1-aaa" "aaa" 1 1 > "$work/hub/run-18"
mkrun ".github/workflows/other.yml" completed success merge_group "gh-readonly-queue/main/pr-1-aaa" "aaa" 1 1 > "$work/hub/run-19"
mkrun ".github/workflows/ci.yml" completed success push main "aaa" 1 1 > "$work/hub/run-30"
mkrun ".github/workflows/ci.yml" completed success workflow_dispatch main "aaa" 1 1 > "$work/hub/run-31"
mkrun ".github/workflows/ci.yml" completed success push main "aaa" 1 1 > "$work/hub/run-32"
mkrun ".github/workflows/ci.yml" completed success push main "aaa" 1 1 > "$work/hub/run-33"
mkrun ".github/workflows/ci.yml" completed success push other "aaa" 1 1 > "$work/hub/run-40"
mkrun ".github/workflows/ci.yml" completed success push main "bbb" 1 1 > "$work/hub/run-41"
echo '{"status":"ahead"}' > "$work/hub/cmp-aaa"
echo '{"status":"diverged"}' > "$work/hub/cmp-bbb"
{
  art false "$iso_now" good 20 "task/other" "aaa" 1 1
  art false "$iso_now" good 21 "gh-readonly-queue/wave5/pr-1-aaa" "aaa" 1 1
  art false "$iso_now" good 22 "main" "aaa" 1 2
  art false "$iso_now" good 17 "main" "aaa" null null
  art true "$iso_now" good 23 "main" "aaa" 1 1
  art false "$iso_old" good 24 "main" "aaa" 1 1
  art false "$iso_now" good 11 "gh-readonly-queue/main/pr-1-aaa" "aaa" 1 1
  art false "$iso_now" good 12 "gh-readonly-queue/main/pr-1-bbb" "bbb" 1 1
  art false "$iso_now" good 13 "main" "aaa" 1 1
  art false "$iso_now" good 14 "main" "aaa" 1 1
  art false "$iso_now" good 15 "main" "aaa" 1 1
  art false "$iso_now" good 16 "main" "aaa" 1 1
  art false "$iso_now" good 18 "gh-readonly-queue/main/pr-1-aaa" "aaa" 1 1
  art false "$iso_now" good 19 "gh-readonly-queue/main/pr-1-aaa" "aaa" 1 1
  art false "$iso_now" torn 30 "main" "aaa" 1 1
  art false "$iso_now" oldlist 30 "main" "aaa" 1 1
  art false "$iso_now" good 40 "main" "aaa" 1 1
  art false "$iso_now" good 41 "main" "aaa" 1 1
  art false "$iso_now" null 30 "main" "aaa" 1 1
  art false "$iso_now" good 30 "main" "aaa" 1 1 "fuzz-passed-read"
} | jq -s '{artifacts: .}' > "$work/hub/artifacts"
GH_LOG="$work/gh-reject.log" "$here/fuzz-passed.sh" fetch "$work/fetched.tsv" "$now" > /dev/null
is "foreign, fork, null-id, expired, old, red, running, wrong-event/path, diverged, mismatched-run, null-url, fuzz-passed-read and broken lists give empty" 0 "$(wc -c < "$work/fetched.tsv")"
is "null archive_download_url never invokes gh api null" 0 "$(grep -c 'api null' "$work/gh-reject.log" || true)"
is "fetch passes timeout <= 20 to gh api" 0 "$(awk '$1 > 20 || $1 < 1 { bad = 1 } END { print (NR > 0 && !bad ? 0 : 1) }' "$TO_LOG")"
# Join up to newest 3 usable lists, skipping broken/untrusted ones; newest last-used wins with its run; 4th usable ignored
key_a="$(printf '1%.0s' {1..64})"
key_b="$(printf '2%.0s' {1..64})"
key_c="$(printf '3%.0s' {1..64})"
key_d="$(printf '4%.0s' {1..64})"
key_e="$(printf '5%.0s' {1..64})"
stamp_1=$((now - 5 * 86400))
stamp_2=$((now - 3 * 86400))
stamp_3=$((now - 1 * 86400))
{
  printf '# fuzz-passed v1 run=30 created=%s\n' "$now"
  printf '%s\t%s\t%s\t10\n' "$key_a" "$target" "$stamp_1"
  printf '%s\t%s\t%s\t30\n' "$key_b" "$target2" "$stamp_3"
} > "$work/l1.tsv"
{
  printf '# fuzz-passed v1 run=31 created=%s\n' "$stamp_3"
  printf '%s\t%s\t%s\t20\n' "$key_a" "$target" "$stamp_2"
  printf '%s\t%s\t%s\t20\n' "$key_c" "$target" "$stamp_1"
} > "$work/l2.tsv"
{
  printf '# fuzz-passed v1 run=32 created=%s\n' "$stamp_2"
  printf '%s\t%s\t%s\t15\n' "$key_b" "$target2" "$stamp_2"
  printf '%s\t%s\t%s\t15\n' "$key_d" "$target2" "$stamp_1"
} > "$work/l3.tsv"
{
  printf '# fuzz-passed v1 run=33 created=%s\n' "$stamp_1"
  printf '%s\t%s\t%s\t12\n' "$key_e" "$target" "$stamp_1"
} > "$work/l4.tsv"
zip_list list1 "$work/l1.tsv"
zip_list list2 "$work/l2.tsv"
zip_list list3 "$work/l3.tsv"
zip_list list4 "$work/l4.tsv"
{
  art false "$iso_now" torn 30 "main" "aaa" 1 1
  art false "$iso_now" list1 30 "main" "aaa" 1 1
  art false "$iso_now" list4 11 "gh-readonly-queue/main/pr-1-aaa" "aaa" 1 1
  art false "$iso_now" list2 31 "main" "aaa" 1 1
  art false "$iso_now" null 30 "main" "aaa" 1 1
  art false "$iso_now" list3 32 "main" "aaa" 1 1
  art false "$iso_now" list4 33 "main" "aaa" 1 1
} | jq -s '{artifacts: .}' > "$work/hub/artifacts"
"$here/fuzz-passed.sh" fetch "$work/joined3.tsv" "$now" > "$work/joined3.log"
is "joined 3-list output passes ok" 0 "$("$here/fuzz-passed.sh" ok "$work/joined3.tsv" "$now" 2> /dev/null; echo $?)"
is "key_a picks newer last-used date and run from list 2" "$key_a	$target	$stamp_2	20" "$(grep "^$key_a	" "$work/joined3.tsv")"
is "key_b picks newer last-used date and run from list 1" "$key_b	$target2	$stamp_3	30" "$(grep "^$key_b	" "$work/joined3.tsv")"
is "key_c kept from list 2" 20 "$("$here/fuzz-passed.sh" lookup "$work/joined3.tsv" "$key_c" "$now")"
is "key_d kept from list 3" 15 "$("$here/fuzz-passed.sh" lookup "$work/joined3.tsv" "$key_d" "$now")"
is "4th usable list ignored" 0 "$(grep -c "^$key_e	" "$work/joined3.tsv" || true)"
# Artifact listing scans up to 20 entries (finds #15, skips #21)
{
  for idx in $(seq 1 14); do art false "$iso_now" good 11 "gh-readonly-queue/main/pr-1-aaa" "aaa" 1 1; done
  art false "$iso_now" list1 30 "main" "aaa" 1 1
} | jq -s '{artifacts: .}' > "$work/hub/artifacts"
"$here/fuzz-passed.sh" fetch "$work/pos15.tsv" "$now" > /dev/null
is "artifact at position 15 is found" 30 "$("$here/fuzz-passed.sh" lookup "$work/pos15.tsv" "$key_b" "$now")"
{
  for idx in $(seq 1 20); do art false "$iso_now" good 11 "gh-readonly-queue/main/pr-1-aaa" "aaa" 1 1; done
  art false "$iso_now" list1 30 "main" "aaa" 1 1
} | jq -s '{artifacts: .}' > "$work/hub/artifacts"
"$here/fuzz-passed.sh" fetch "$work/pos21.tsv" "$now" > /dev/null
is "artifact at position 21 is past scan cap of 20" 0 "$(wc -c < "$work/pos21.tsv")"
# The cap of 90 s over all calls. The copy reads its seconds from a file, so only the test moves its clock.
cp "$here/fuzz-passed.sh" "$work/fp-short.sh" && chmod +x "$work/fp-short.sh"
other "$work/fp-short.sh" '90 - SECONDS' '90 - $(cat "$CLOCK")'
other "$work/fp-short.sh" '[ "$SECONDS" -ge 90 ]' '[ "$(cat "$CLOCK")" -ge 90 ]'
export CLOCK="$work/clock"
{
  art false "$iso_now" good 30 "main" "aaa" 1 1
  art false "$iso_now" good 31 "main" "aaa" 1 1
} | jq -s '{artifacts: .}' > "$work/hub/artifacts"
cat > "$work/bin/gh-slow" << 'GH'
#!/usr/bin/env bash
. "$TESTTIME_UNTIL"
testtime_hang
touch "$HUB/gh-finished"
jq -r "$4" "$HUB/artifacts"
GH
chmod +x "$work/bin/gh-slow"
rm -f "$work/hub/gh-finished"
: > "$TO_LOG"
cp "$work/bin/gh" "$work/bin/gh-save"
ln -sf "$work/bin/gh-slow" "$work/bin/gh"
echo 88 > "$CLOCK"
"$work/fp-short.sh" fetch "$work/fetched-to.tsv" "$now" > "$work/fetched-to.log"
is "fetch stops on per-call timeout limit" 0 "$(wc -c < "$work/fetched-to.tsv")"
is "timeout killed slow gh before it succeeded" 0 "$([ -f "$work/hub/gh-finished" ] && echo 1 || echo 0)"
is "per-call timeout capped at 2" 2 "$(head -n 1 "$TO_LOG")"
mv "$work/bin/gh-save" "$work/bin/gh"
# Test loop deadline keeps partial result and stops before artifact 2 (kills r08)
: > "$work/gh-partial.log"
echo 0 > "$CLOCK"
GH_LOG="$work/gh-partial.log" UNZIP_TAKES=90 "$work/fp-short.sh" fetch "$work/fetched-partial.tsv" "$now" > "$work/fetched-partial.log"
is "time limit keeps already fetched list" 100 "$("$here/fuzz-passed.sh" lookup "$work/fetched-partial.tsv" "$base_key" "$now")"
is "time limit stops loop before second artifact" 0 "$(grep -c 'actions/runs/31' "$work/gh-partial.log" || true)"
is "time limit logs partial count" 1 "$(grep -c 'time limit reached' "$work/fetched-partial.log" || true)"
for case_id in "10:gh-readonly-queue/main/pr-1-aaa:green merge group on main" "30:main:green push on main" "31:main:green workflow_dispatch on main"; do
  IFS=: read -r cid cbr clabel <<< "$case_id"
  printf '[%s]\n' "$(art false "$iso_now" good "$cid" "$cbr" "aaa" 1 1)" | jq '{artifacts: .}' > "$work/hub/artifacts"
  "$here/fuzz-passed.sh" fetch "$work/fetched.tsv" "$now" > /dev/null
  is "$clabel accepted" 100 "$("$here/fuzz-passed.sh" lookup "$work/fetched.tsv" "$base_key" "$now")"
done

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
printf '%s\0' 15000 200000 600 "$fe/seeds/a" > "$fe/pgiven"
: > "$fe/punnamed"
pass_key="$(key_with "$here/fuzz-passed.sh" "$fe/pass_t/bin" "$fe/pass_t/run.sh" "$fe/pgiven" "$fe/punnamed" "$fe/buck-out/v2/art/toolchains/t/__llvm__/tree/bin/llvm-symbolizer" "$img" ordinary 1 15000 "$fe/.github/ci/fuzz-seccomp.json" "$here/fuzz.sh")"
chg_key="$(key_with "$here/fuzz-passed.sh" "$fe/chg_t/bin" "$fe/chg_t/run.sh" "$fe/pgiven" "$fe/punnamed" "$fe/buck-out/v2/art/toolchains/t/__llvm__/tree/bin/llvm-symbolizer" "$img" ordinary 1 15000 "$fe/.github/ci/fuzz-seccomp.json" "$here/fuzz.sh")"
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
is "a failed run does not enter out.passed" 0 "$(grep -c 'simple//made/up:fail_t' "$fe/out.passed" || true)"
is "a pass with fewer tries enters out.passed" 1 "$(grep -c '^new	[0-9a-f]\{64\}	simple//made/up:cut_t	600$' "$fe/out.passed" || true)"
is "used entry recorded in out.passed" 1 "$(grep -c "^used	$pass_key	simple//made/up:pass_t	555$" "$fe/out.passed" || true)"
is "log counts passed before apart" 1 "$(grep -c '1 passed before, 1 failed' "$fe/log" || true)"

# a run with fewer or shared tries is found again, and only by the same seed with as many tries
"$here/fuzz-passed.sh" join "$fe/none.tsv" "$fe/shares.tsv" 600 "$now" "$fe/out.passed" > /dev/null
shares() { # shares SPEC: how many runs of cut_t with SPEC are left out, and how many are made
  local shares_code=0
  : > "$fe/build.calls"
  (cd "$fe" && FUZZ_RUNS=15000 FUZZ_PASSED="$fe/shares.tsv" GITHUB_RUN_ID=601 "$here/fuzz.sh" "$fe/shares" "simple//made/up:cut_t=$1") > "$fe/shares.log" 2>&1 || shares_code=$?
  echo "$shares_code $(grep -c 'passed before (run 600)' "$fe/shares.verdicts") $(grep -c '	pass	' "$fe/shares.verdicts")"
}
is "the same share is left out" "0 1 0" "$(shares 1@5000)"
is "another seed of the share runs" "0 1 1" "$(shares 1,2@5000)"
is "the same seed with other tries runs" "0 0 1" "$(shares 1@7500)"
is "the same seed with all tries runs" "0 0 1" "$(shares 1)"

# what the run says it made decides: short of its budget, or a budget under the tries asked, is no pass; a run that adds nothing is made again with all
cp "$fe/cut_t/run.sh" "$fe/cut_t/run.whole"
made_up() { # made_up OLD NEW: cut_t with 5000 tries and OLD replaced by NEW in its script: exit code, passes, lines for the list, times it ran
  local made_code=0
  [ "$(grep -cF -- "$1" "$fe/cut_t/run.whole")" = 1 ] || fail "'$1' does not stand once in the script of cut_t"
  cp "$fe/cut_t/run.whole" "$fe/cut_t/run.sh"
  other "$fe/cut_t/run.sh" "$1" "$2"
  : > "$fe/cut_t/ran"
  (cd "$fe" && FUZZ_RUNS=15000 FUZZ_PASSED="$fe/passed.tsv" GITHUB_RUN_ID=602 "$here/fuzz.sh" "$fe/made" simple//made/up:cut_t=1@5000) > "$fe/made.log" 2>&1 || made_code=$?
  cp "$fe/cut_t/run.whole" "$fe/cut_t/run.sh"
  echo "$made_code $(grep -c '	pass	' "$fe/made.verdicts") $(grep -c '^new	' "$fe/made.passed") $(grep -c ran "$fe/cut_t/ran")"
}
is "a whole run enters the list" "0 1 1 1" "$(made_up '"runs_done\":$8' '"runs_done\":$8')"
is "fewer runs done than the budget: not in the list" "1 0 0 1" "$(made_up '"runs_done\":$8' '"runs_done\":4999')"
is "a budget under the tries asked: not in the list" "1 0 0 1" "$(made_up '{\"budget\":$8,\"runs_done\":$8}' '{\"budget\":4999,\"runs_done\":4999}')"
is "nothing added with fewer tries: once more with all, then in the list" "0 1 1 2" "$(made_up 'echo "pass" > "$4"' 'echo "pass" > "$4"; [ "$8" = 15000 ] || echo "fail rc=0" > "$4"')"

# FUZZ_IMAGE_ID="" means not pinned image: do not read image.id from disk; target runs
: > "$fe/build.calls"
(cd "$fe" && FUZZ_RUNS=15000 FUZZ_IMAGE_ID="" FUZZ_PASSED="$fe/passed.tsv" "$here/fuzz.sh" "$fe/out-emptyimg" simple//made/up:pass_t) > /dev/null 2>&1
is "empty FUZZ_IMAGE_ID disables image.id fallback" 0 "$(grep -c 'passed before' "$fe/out-emptyimg.verdicts" || true)"
is "empty FUZZ_IMAGE_ID runs target" 1 "$(grep -cx 'simple//made/up:pass_t' "$fe/build.calls" || true)"

# missing [needed] file prevents skipping (kills m20)
: > "$fe/build.calls"
mv "$fe/pass_t/needed" "$fe/pass_t/needed.bak"
(cd "$fe" && FUZZ_RUNS=15000 FUZZ_PASSED="$fe/passed.tsv" "$here/fuzz.sh" "$fe/out-noned" simple//made/up:pass_t) > /dev/null 2>&1
mv "$fe/pass_t/needed.bak" "$fe/pass_t/needed"
is "missing needed file runs target" 0 "$(grep -c 'passed before' "$fe/out-noned.verdicts" || true)"

# in-image.sh: ro mount after RUNNER_TEMP, and SIMPLE_IMAGE pin check (kills m32)
mkdir -p "$work/imroot/.github/ci/worker-image" "$work/imtemp" "$work/imbin"
echo "$img" > "$work/imroot/.github/ci/worker-image/image.id"
: > "$work/imtemp/fuzz-passed.tsv"
cat > "$work/imbin/docker" << 'DK'
#!/usr/bin/env bash
[ "$1" != version ] || { echo test; exit 0; }
printf '%s\n' "$@"
DK
chmod +x "$work/imbin/docker"
im_ok="$(cd "$work/imroot" && PATH="$work/imbin:$PATH" BUCK2_BIN=/bin/true RUNNER_TEMP="$work/imtemp" SIMPLE_IMAGE="simple-worker:${img:7:12}" FUZZ_NAMES_ONLY="" FUZZ_PASSED="$work/imtemp/fuzz-passed.tsv" "$here/in-image.sh" true)"
im_bad="$(cd "$work/imroot" && PATH="$work/imbin:$PATH" BUCK2_BIN=/bin/true RUNNER_TEMP="$work/imtemp" SIMPLE_IMAGE="simple-worker:deadbeefdead" FUZZ_NAMES_ONLY="" FUZZ_PASSED="$work/imtemp/missing.tsv" "$here/in-image.sh" true)"
is "in-image passes pinned FUZZ_IMAGE_ID on match" 1 "$(grep -cx "FUZZ_IMAGE_ID=$img" <<< "$im_ok" || true)"
is "in-image passes empty FUZZ_IMAGE_ID on mismatch" 1 "$(grep -cx 'FUZZ_IMAGE_ID=' <<< "$im_bad" || true)"
is "in-image mounts FUZZ_PASSED ro after RUNNER_TEMP" yes "$(awk -v rt="$work/imtemp:$work/imtemp" -v fp="$work/imtemp/fuzz-passed.tsv:$work/imtemp/fuzz-passed.tsv:ro" '$0 == rt { r = NR } $0 == fp { p = NR } END { print (r > 0 && p > r ? "yes" : "no") }' <<< "$im_ok")"
is "in-image omits ro mount when FUZZ_PASSED missing" 0 "$(grep -c 'missing.tsv:ro' <<< "$im_bad" || true)"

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
GATE_RECORD=1 GATE_RECORD_SPOOL="$work/rep.spool" GATE_RECORD_MIN_FREE_GB=0 "$here/gate-record" --exit 0 --verdicts "$work/rep.verdicts"
gzip -dc "$work"/rep.spool/rec-*/verdicts.jsonl.gz | jq -se 'map(select(.target == "simple//a:p" and .kind == "ordinary"))
  | length == 1 and (.[0] | .verdict == "passed before (run 555)" and .passed_before == 555 and (has("report") | not))' > /dev/null || fail "gate-record mishandled passed before"
"$here/gate-record-test.sh" || fail "gate-record-test.sh failed"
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
  "issue list") echo "$*" >> "$NHUB/list.args"
    if [ -f "$NHUB/bad-list" ]; then echo "<html>not json</html>"; exit 0; fi
    {
      for f in "$NHUB"/open-*; do [ -f "$f" ] && jq -n --argjson number "${f##*-}" --rawfile body "$NHUB/issue-${f##*-}" --rawfile title "$NHUB/title-${f##*-}" '{number: $number, body: $body, title: $title}'; done
      if [ -f "$NHUB/empty-null-body" ]; then
        echo '{"number":901,"body":"","title":"empty"}'
        echo '{"number":902,"body":null,"title":"null"}'
      fi
    } | jq -s . | filtered ;;
  "issue create") [ ! -f "$NHUB/no-create" ] || [ "$(opt --label)" = fuzz:nightly ] || exit 1
    num=$(($(find "$NHUB" -name 'issue-*' | wc -l) + 1)); cp "$(opt --body-file)" "$NHUB/issue-$num"; touch "$NHUB/open-$num"; opt --title > "$NHUB/title-$num"; opt --label > "$NHUB/label-$num" ;;
  "issue edit") [ ! -f "$NHUB/no-edit" ] || exit 1
    cp "$(opt --body-file)" "$NHUB/issue-$3"; opt --title > "$NHUB/title-$3" ;;
  "issue comment") if [ -f "$NHUB/fail-comment" ]; then exit 1; fi
    body_text="$(opt --body)"
    if [ -f "$NHUB/flaky-comment" ] && [[ "$body_text" == "Still red on nightly run"* ]]; then mv "$NHUB/flaky-comment" "$NHUB/flaky-done"; exit 1; fi
    printf '%s\n' "$body_text" >> "$NHUB/comments-$3" ;;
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
    "$here/main-red.sh" find "$work/ndir" > "$work/nlog" 2>&1 && NHUB="$work/nhub" NREP="$work/nrep" GREEN="$1" EVENT="$2" REF=refs/heads/main SHA="$sha1" RUN="$3" ATTEMPT=1 RED_WAIT=0 GITHUB_SERVER_URL=https://hub \
    "$here/main-red.sh" write "$work/ndir" >> "$work/nlog" 2>&1)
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
is "nightly issue list uses limit 1000" 0 "$(awk '/--label fuzz:nightly/ { n++; if ($0 !~ /--limit 1000/) bad = 1 } END { print (n > 0 && !bad ? 0 : 1) }' "$work/nhub/list.args")"
touch "$work/nhub/flaky-comment"
run_red failure schedule 1020
is "flaky nightly comment consumed retry flag" 1 "$([ -f "$work/nhub/flaky-done" ] && echo 1 || echo 0)"
is "flaky comment retries and succeeds" 1 "$(grep -c 'commented nightly fuzz issue' "$work/nlog" || true)"
touch "$work/nhub/empty-null-body"
run_red failure schedule 10205
is "empty and null issue bodies do not abort main-red" 1 "$(grep -c 'commented nightly fuzz issue' "$work/nlog" || true)"
rm -f "$work/nhub/empty-null-body"
touch "$work/nhub/no-edit"
edit_rc=0
run_red failure schedule 10206 || edit_rc=$?
is "main:red edit failure keeps exit 1" 1 "$edit_rc"
is "main:red edit failure logs error" 1 "$(grep -c 'could not update issue' "$work/nlog" || true)"
is "main:red edit failure does not log updated" 0 "$(grep -c 'updated issue' "$work/nlog" || true)"
is "main:red edit failure still comments fuzz:nightly" 1 "$(grep -c 'commented nightly fuzz issue' "$work/nlog" || true)"
rm -f "$work/nhub/no-edit"
touch "$work/nhub/fail-comment"
run_red failure schedule 1021
is "failed comment does not log commented" 0 "$(grep -c 'commented nightly fuzz issue' "$work/nlog" || true)"
is "failed comment logs error" 1 "$(grep -c 'could not comment nightly fuzz issue' "$work/nlog" || true)"
rm -f "$work/nhub/fail-comment" "$work/nhub/flaky-done"
touch "$work/nhub/bad-list"
run_red failure schedule 1022
is "non-json issue list logs none updated" 1 "$(grep -c 'none updated' "$work/nlog" || true)"
rm -f "$work/nhub/bad-list"
printf 'simple//p:a--><b>x</b>\nsimple//p:a:b\n' > "$work/nrep/report-fuzz-1/fuzz-1.red"
run_red failure schedule 1023
is "invalid nightly target left out with log" 2 "$(grep -c 'left out invalid nightly fuzz target' "$work/nlog" || true)"
is "invalid nightly target opened no issue" 1 "$(grep -lx 'fuzz:nightly' "$work/nhub"/label-* | wc -l)"
printf 'simple//made/up:night_fuzz\n' > "$work/nrep/report-fuzz-1/fuzz-1.red"
run_red success schedule 103
is "green night leaves fuzz:nightly open" 1 "$([ -f "$work/nhub/open-$fnum" ] && echo 1 || echo 0)"
# main:red create failure still writes fuzz:nightly and exits 1
rm -f "$work/nhub"/open-* "$work/nhub"/issue-* "$work/nhub"/label-* "$work/nhub"/title-* "$work/nhub"/comments-*
touch "$work/nhub/no-create"
red_rc=0
run_red failure schedule 1024 || red_rc=$?
is "main:red create failure keeps exit 1" 1 "$red_rc"
is "main:red create failure still opens fuzz:nightly" 1 "$(find "$work/nhub" -name 'open-*' | wc -l)"
rm -f "$work/nhub/no-create"
fnum="$(grep -l 'fuzz:nightly' "$work/nhub"/label-* | head -n 1 | sed 's/.*-//')"

# --- workflow assertions
awk -f "$here/yaml.awk" "$here/../workflows/ci.yml" > "$work/ci.json" || fail "ci.yml cannot be read"
truth() { # truth EXPRESSION EVENT REF FULL NIGHTLY: yes or no, what GitHub makes of the condition when both jobs before it are green
  local said="$1"
  said="${said#"\${{"}" said="${said%"}}"}"
  said="$(sed -E "s/needs[.][a-z-]+[.]result/'success'/g; s/cancelled[(][)]/0/g; s/github[.]event_name/'$2'/g; s#github[.]ref#'$3'#g; s/inputs[.]full/'$4'/g; s/inputs[.]nightly/'$5'/g; s/'/\"/g" <<< "$said")"
  [[ ! "$(sed 's/"[^"]*"//g' <<< "$said")" =~ [a-zA-Z] ]] || { echo "not read: $said"; return; }
  awk "BEGIN { print ($said) ? \"yes\" : \"no\" }" 2>&1
}
passed_if="$(jq -r '.jobs["fuzz-passed"].if' "$work/ci.json")" main=refs/heads/main
is "the list is written after a merge group" yes "$(truth "$passed_if" merge_group refs/heads/gh-readonly-queue/main/pr-1-aaa "" "")"
is "and after a push to main" yes "$(truth "$passed_if" push $main "" "")"
is "but to no other branch" no "$(truth "$passed_if" push refs/heads/other "" "")"
is "and after a full run of main" yes "$(truth "$passed_if" workflow_dispatch $main true "")"
is "but of no other branch" no "$(truth "$passed_if" workflow_dispatch refs/heads/other true "")"
is "and not after one like the nightly" no "$(truth "$passed_if" workflow_dispatch $main true true)"
is "nor after a run by hand that is not full" no "$(truth "$passed_if" workflow_dispatch $main "" "")"
is "nor after the nightly" no "$(truth "$passed_if" schedule $main "" "")"
report_full="$(jq -r '.jobs.fuzz.steps[] | select(.name // "" | startswith("Fuzz smoke")) | .env.REPORT_FULL' "$work/ci.json")"
is "the full report is asked for by a 1, else by nothing" yes "$([[ "$report_full" == *") && '1' || '' }}" ]] && echo yes)"
for row in "schedule  yes" "workflow_dispatch true yes" "merge_group  no" "push  no" "pull_request  no"; do
  IFS=' ' read -r event full want <<< "${row/  / - }"
  is "the full report in $row" "$want" "$(truth "$report_full" "$event" $main "${full#-}" "")"
done
cat > "$work/rules.jq" << 'JQ'
def there: if . == null then error("a part of the workflow is missing") else . end;
def want($right; $words): if $right then empty else $words end;
def step($words): [.steps[] | select(.run // "" | contains($words))];
def action($words; $name): [.steps[] | select((.uses // "" | contains($words)) and .with.name == $name)][0] // {};
def by_day: "github.event_name != 'schedule' && !inputs.nightly";
.jobs as $jobs | $jobs["fuzz-passed"] as $passed | $jobs["fuzz-plan"] as $plan | $jobs.fuzz as $fuzz |
want([$jobs | to_entries[] | select(.value.name == "fuzz passed") | .key] == ["fuzz-passed"]; "one job has the name fuzz passed"),
want($passed.permissions == {contents: "read", actions: "read"}; "fuzz passed may read and nothing else"),
want($jobs["ci-green"].needs | there | index("fuzz-passed") | not; "ci green must not wait for fuzz passed"),
want(($passed.needs | index("ci-green")) and ($passed.needs | index("fuzz")); "fuzz passed must need ci green and fuzz"),
want(($passed.if | test("needs\\.ci-green\\.result\\s*==\\s*'success'")) and ($passed.if | test("needs\\.fuzz\\.result\\s*==\\s*'success'")) and ($passed.if | contains("!inputs.nightly"));
  "fuzz passed must ask for both results, and for no nightly"),
want(($passed.concurrency.group | contains("prod-release-twin-")) and ($passed.concurrency.group | contains("prod-ci-green") | not); "the place of fuzz passed: \($passed.concurrency)"),
want($passed["timeout-minutes"] == 5; "fuzz passed must end after 5 minutes"),
want($passed | (step("fuzz.sh") + step("in-image.sh")) == []; "fuzz passed must not run a fuzz"),
([$passed.steps[] | select(.uses // "" | contains("upload-artifact@"))][0] // {} | want(.with.name == "fuzz-passed" and .with["retention-days"] == 14; "the list is kept 14 days as fuzz-passed")),
want($plan.permissions == {contents: "read", actions: "read"}; "fuzz-plan may read and nothing else"),
want(($plan | step("fuzz-passed.sh fetch")[0] // {} | .if) == by_day; "fuzz-plan fetches the list by day only"),
($plan | action("upload-artifact@"; "fuzz-passed-read") | want(.with["retention-days"] == 1 and .["continue-on-error"] == true and .["timeout-minutes"] == 5 and .if == by_day;
  "fuzz-plan hands the list on for a day, by day, and may fail in it")),
want($fuzz.permissions == {contents: "read"}; "fuzz may read the code and nothing else"),
want($fuzz | tostring | contains("GH_TOKEN") | not; "GH_TOKEN must stay out of the fuzz job"),
want(($fuzz.needs | index("fuzz-plan")) and ($fuzz | has("if") | not); "fuzz needs fuzz-plan and has no condition"),
want($fuzz | step("fuzz-passed.sh fetch") == []; "fuzz must not fetch the list itself"),
($fuzz | action("download-artifact@"; "fuzz-passed-read") | want(.["continue-on-error"] == true and .["timeout-minutes"] == 5 and .with.path == "${{ runner.temp }}";
  "fuzz takes the list from fuzz-plan and may fail in it")),
([$fuzz.steps[] | select(.name // "" | startswith("Fuzz smoke"))][0] // {}
  | want((.env.FUZZ_PASSED // "" | contains("schedule") and contains("''")) and (.run // "" | contains("[ -z \"$REPORT_FULL\" ]")); "the fuzz step takes no list at night, and asks REPORT_FULL")),
want([$fuzz.steps[] | select((.uses // "" | contains("upload-artifact@")) and (.with.name // "" | startswith("report-fuzz-")))][0].with["retention-days"]
  == "${{ (github.event_name == 'schedule' || inputs.full) && 30 || 3 }}"; "the reports of fuzz are kept 30 days or 3"),
([$jobs | to_entries[] | select((.value.permissions // {}).issues == "write") | .key] | sort
  | want(. == ["deploy", "deploy-again", "deploy-fallback", "main-red"]; "these jobs may write issues: \(.)"))
JQ
jq -r -f "$work/rules.jq" "$work/ci.json" > "$work/wrong" || fail "the rules for ci.yml cannot be asked"
while IFS= read -r line; do fail "$line"; done < "$work/wrong"
ok
# timings job keeps previous fuzz-seconds.tsv when only fuzz-*.reused exist (kills m40)
mkdir -p "$work/tm/report" "$work/tm/timings" "$work/tm/bin"
printf '1\n' > "$work/tm/report/fuzz-1.reused"
cat > "$work/tm/bin/fs" << 'FS'
#!/usr/bin/env bash
[ "$1" != join ] || echo "joined" > "${FS_LOG:-/dev/null}"
exit 0
FS
chmod +x "$work/tm/bin/fs"
tm_script="$(jq -r '[.jobs.timings.steps[].run // "" | select(contains("fuzz-seconds.sh join"))][0] // error("no step joins")' "$work/ci.json")"
tm_root="$work/tm/repo"
mkdir -p "$tm_root/.github/ci"
ln -sf "$work/tm/bin/fs" "$tm_root/.github/ci/fuzz-seconds.sh"
printf 'simple//a:p\t5.0\n' > "$tm_root/.github/ci/fuzz-seconds.tsv"
(cd "$tm_root" && RUNNER_TEMP="$work/tm" FS_LOG="$work/tm/fs.log" bash -euo pipefail -c "$tm_script") > "$work/tm.log"
is "timings keeps table when all fuzz targets reused" "simple//a:p	5.0" "$(cat "$work/tm/timings/fuzz-seconds.tsv")"
is "timings skips join when only reused exist" 0 "$([ -f "$work/tm/fs.log" ] && echo 1 || echo 0)"
printf 'simple//a:p\t6.0\n' > "$work/tm/report/fuzz-1.seconds"
(cd "$tm_root" && RUNNER_TEMP="$work/tm" FS_LOG="$work/tm/fs.log" bash -euo pipefail -c "$tm_script") > "$work/tm.log"
is "timings runs join when seconds exist" 1 "$([ -f "$work/tm/fs.log" ] && echo 1 || echo 0)"
rm -f "$work/tm/fs.log" "$work/tm/report/fuzz-1.seconds" "$work/tm/report/fuzz-1.reused"
(cd "$tm_root" && RUNNER_TEMP="$work/tm" FS_LOG="$work/tm/fs.log" bash -euo pipefail -c "$tm_script") > "$work/tm.log"
is "timings runs join when neither seconds nor reused exist" 1 "$([ -f "$work/tm/fs.log" ] && echo 1 || echo 0)"

# --- planted faults: each mutated copy must be detected by our checks
plant() {
  local name="$1" src="$2" pat="$3" rep="$4"
  cp "$src" "$work/mutant.sh" && chmod +x "$work/mutant.sh"
  other "$work/mutant.sh" "$pat" "$rep"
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
mkrun ".github/workflows/ci.yml" completed success merge_group "task/other" "aaa" 1 1 > "$work/hub/run-20"
printf '[%s]\n' "$(art false "$iso_now" good 20 "task/other" "aaa" 1 1)" | jq '{artifacts: .}' > "$work/hub/artifacts"
"$work/mutant.sh" fetch "$work/mut-fetched.tsv" "$now" > /dev/null
is "planted fault: foreign branch accepted" 1 "$([ -s "$work/mut-fetched.tsv" ] && echo 1 || echo 0)"
plant "night-skip" "$here/fuzz.sh" '[ -z "${FUZZ_NAMES_ONLY:-}" ] && [ -n "${FUZZ_PASSED:-}" ]' '[ -n "${FUZZ_PASSED:-}" ]'
mkdir -p "$work/mutbin"
cp "$work/mutant.sh" "$work/mutbin/fuzz.sh" && chmod +x "$work/mutbin/fuzz.sh"
ln -sf "$here/fuzz-passed.sh" "$here/downloads.sh" "$work/mutbin/"
mut_pass_key="$(key_with "$here/fuzz-passed.sh" "$fe/pass_t/bin" "$fe/pass_t/run.sh" "$fe/pgiven" "$fe/punnamed" "$fe/buck-out/v2/art/toolchains/t/__llvm__/tree/bin/llvm-symbolizer" "$img" ordinary 1 15000 "$fe/.github/ci/fuzz-seccomp.json" "$work/mutbin/fuzz.sh")"
printf '# fuzz-passed v1 run=555 created=%s\n%s\tsimple//made/up:pass_t\t%s\t555\n' "$now" "$mut_pass_key" "$now" > "$fe/mut-passed.tsv"
(cd "$fe" && FUZZ_RUNS=15000 FUZZ_NAMES_ONLY=1 FUZZ_PASSED="$fe/mut-passed.tsv" "$work/mutbin/fuzz.sh" "$fe/mnight" simple//made/up:pass_t) > /dev/null 2>&1 || true
is "planted fault: nightly skips via fuzz-passed" 1 "$(grep -c 'passed before' "$fe/mnight.verdicts" || true)"
ln -sf "$work/bin/gh-red" "$work/bin/gh"
plant "night-close" "$here/main-red.sh" 'echo "main-red: closed issue #$number"' 'echo "main-red: closed issue #$number"'
other "$work/mutant.sh" 'if [ "$verdict" = green ]; then' 'if [ "$verdict" = green ]; then rm -f "$NHUB"/open-*;'
ln -sf "$here/full-runs.sh" "$work/mutbin/"
cp "$work/mutant.sh" "$work/mutbin/main-red.sh" && chmod +x "$work/mutbin/main-red.sh"
(cd "$work/repo" && NHUB="$work/nhub" NREP="$work/nrep" GREEN=success EVENT=schedule REF=refs/heads/main SHA="$sha1" RUN=104 ATTEMPT=1 RED_WAIT=0 GITHUB_SERVER_URL=https://hub \
  "$work/mutbin/main-red.sh" find "$work/ndir" > /dev/null && NHUB="$work/nhub" NREP="$work/nrep" GREEN=success EVENT=schedule REF=refs/heads/main SHA="$sha1" RUN=104 ATTEMPT=1 RED_WAIT=0 GITHUB_SERVER_URL=https://hub \
  "$work/mutbin/main-red.sh" write "$work/ndir" > /dev/null)
is "planted fault: green night closes fuzz:nightly" 0 "$([ -f "$work/nhub/open-$fnum" ] && echo 1 || echo 0)"

[ "$bad" = 0 ] || exit 1
echo "fuzz-passed-test: $n of $n cases ok"