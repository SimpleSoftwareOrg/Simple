#!/usr/bin/env bash
# Tests of tools/evlock.sh on the sample tree tools/tests/fixtures/demo, whose six catalogs are clean: every kind of fault in a catalog, a lock file or
# tools/evscopes.toml is named, what may change may, and `write` writes the lock that the tree holds. The gate's own self test (selftest/catalog.sh) holds
# the rules one by one. Without the tools of the gate only the wrong calls run and the rest is skipped.   bash tools/tests/test_evlock.sh [JOBS]
set -uo pipefail
export LC_ALL=C EVLOCK_JOBS=1 GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
export evlock=$here/../evlock.sh
work=$(mktemp -d)
export work
trap 'rm -r "$work"' EXIT
export desk=systems/demo_kiosk/desk/catalog counts=systems/demo_tally/counts/catalog foreign=systems/demo_kiosk/foreign probe=lib/mod/probe/catalog
mkdir "$work/demo" "$work/trees"
cp -r "$here/fixtures/demo/." "$work/demo/"
find "$work/demo" -name BUCK.fixture -execdir mv {} BUCK \;

change() { # change PATH OLD NEW: OLD stands once in PATH, on one line
  [ "$(grep -cF -- "$2" "$1")" = 1 ] || { echo "'$2' is not once in $1"; return 1; }
  old=$2 new=$3 awk '{ at = index($0, ENVIRON["old"]); if (at) $0 = substr($0, 1, at - 1) ENVIRON["new"] substr($0, at + length(ENVIRON["old"])); print }' "$1" > "$1.new"
  mv "$1.new" "$1"
}
keep() { git add -A && git -c user.name=test -c user.email=test@localhost commit -q --allow-empty -m "$1"; }
move() { # move FROM TO: a catalog to another folder, with what its files include
  mkdir -p "$(dirname "$2")" && mv "$1" "$2" && grep -rlF -- "$1" "$2" | xargs -r sed -i "s,$1,$2,g"
}
try() { # try NAME EXIT TEXT COMMAND: COMMAND changes a copy of the sample tree, behind the commit `base` (or makes that commit anew)
  local name=$1 want=$2 text=$3 tree=$work/trees/$1 code=0
  { cp -r "$work/demo" "$tree" && cd "$tree" && git init -q -b base . && keep base && git checkout -q -b change && eval "$4" && keep change; } > "$tree.made" 2>&1 ||
    { echo "$name: the tree cannot be made: $(head -n 2 "$tree.made")"; return; }
  bash "$evlock" lint check grows base > "$tree.said" 2>&1 || code=$?
  if [ "$code" != "$want" ] || ! grep -qF -- "$text" "$tree.said"; then echo "$name: wanted exit $want and '$text', got exit $code: $(head -n 3 "$tree.said")"; fi
}
export -f change keep move try

cat > "$work/cases" <<'E2'
clean|0|6 catalogs with 16 entries, 6 locks of the base, 0 findings|true
row_name|1|"layout_rule":"row-name"|change $counts/counts_catalog.c '"counter", .scalar = EV_U32, .offset = offsetof(counts_add, counter)' '"count", .scalar = EV_U32, .offset = offsetof(counts_add, counter)'
row_name_nested|1|"layout_rule":"row-name"|change $probe/probe_catalog.c '.name = "call.kind"' '.name = "kind"'
row_type|1|"field":"amount"|change $counts/counts_catalog.c 'EV_I32, .offset = offsetof(counts_add, amount)' 'EV_U32, .offset = offsetof(counts_add, amount)'
row_count|1|"field":"reserved"|change $counts/counts_catalog.c 'offsetof(counts_add, reserved), .count = 6' 'offsetof(counts_add, reserved), .count = 5'
row_unknown_constant|1|NO_SUCH_LIMIT|change $counts/counts_catalog.c '.high = COUNTS_AMOUNT_LIMIT}' '.high = NO_SUCH_LIMIT}'
row_unknown_type|1|entry-layout-rule|change $counts/counts_catalog.h 'int32_t amount;' 'int amount;'
pointer_in_a_struct|1|"layout_rule":"pointer"|change $counts/counts_catalog.h 'int32_t amount;' 'int32_t *amount;'
reserved_with_range|1|"layout_rule":"row-reserved-range"|change $desk/desk_catalog.c 'offsetof(desk_ask, reserved), .count = 2}' 'offsetof(desk_ask, reserved), .count = 2, .bounded = true, .low = 1, .high = 9}'
reserved_with_zero|1|"layout_rule":"row-reserved-range"|change $desk/desk_catalog.c 'offsetof(desk_ask, reserved), .count = 2}' 'offsetof(desk_ask, reserved), .count = 2, .bounded = true, .low = 0, .high = 0}'
entry_that_no_catalog_has|1|definition-unlisted|echo 'const ev_entry desk_extra_entry = {.name = "desk.extra", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 0};' >> $desk/desk_catalog.c
source_that_never_ends|2|counts_catalog.c |change $counts/counts_catalog.c 'static const ev_field counts_added_fields[] = {' 'static const ev_field counts_added_fields[] = {{'
name_of_another_system|1|"layout_rule":"catalog-missing"|change $counts/counts_catalog.c '.name = "tally.counts"' '.name = "kiosk.counts"'
name_by_the_scope_file|1|"expected":"demo_tally.counts"|change tools/evscopes.toml '{ name = "tally", root = "systems/demo_tally" }' '"systems/demo_tally"'
library_elsewhere|1|"expected":"other"|move $probe lib/mod/other/catalog
clock_elsewhere|1|clock|move $probe apps/demo/probe && sed -i 's/"probe"/"clock"/; s/"probe\.nested"/"clock.nested"/' apps/demo/probe/probe_catalog.c && sed -i 's/^lock 1 probe /lock 1 clock /; s/ probe\.nested / clock.nested /' apps/demo/probe/probe.lock
outside_of_every_system|1|catalog-outside-system|move $desk systems/stray/desk/catalog
entry_changed|1|entry-changed|change $desk/desk_catalog.c '.role = EV_RESERVED, .offset = offsetof(desk_waiting, reserved)' '.offset = offsetof(desk_waiting, reserved)'
entry_removed|1|desk_answer|change $desk/desk_catalog.c '&desk_answer_entry, ' ''
entries_in_another_order|1|lock-stale|change $desk/desk_catalog.c '&desk_waiting_entry, &desk_answer_entry' '&desk_answer_entry, &desk_waiting_entry'
range_only_in_the_rows|1|"expected":"range field request 0 254"|sed -i '7s/DESK_REQUEST_MAX/254/' $desk/desk_catalog.c
range_line_gone|1|lock-stale|sed -i '/^range field outcome 1 5$/d' $desk/desk.lock
range_line_too_many|1|lock-stale|sed -i 's/^range field outcome 1 5$/&\nrange field total 0 1/' $desk/desk.lock
range_line_twice|1|a range line repeated|sed -i 's/^range field outcome 1 5$/&\n&/' $desk/desk.lock
last_entry_gone|1|not the head line|sed -i '/^3 roll\.present/,/label_bytes/d' $desk/desk.lock
head_of_another_chain|1|the head is not the chain|change $desk/desk.lock 'head 4 097f' 'head 4 197f'
hash_of_a_library_entry|1|lock-stale|change $desk/desk.lock '3 roll.present 991f' '3 roll.present 001f'
hash_of_a_foreign_entry|1|kiosk.foreign|change $foreign/foreign.lock '0 counts.add 2cca' '0 counts.add 3cca'
lock_without_its_last_line_end|1|no line end|truncate -s -1 $desk/desk.lock
lock_that_is_a_link|2|is a link|mv $desk/desk.lock tools/desk.lock.copy && ln -s ../../../../tools/desk.lock.copy $desk/desk.lock
lock_that_was_a_link|2|was a link in base|git checkout -q base && mv $desk/desk.lock kept && ln -s ../../../../kept $desk/desk.lock && keep base && git checkout -q -B change && rm $desk/desk.lock && mv kept $desk/desk.lock
lock_gone|1|catalog-removed|git rm -q $desk/desk.lock $desk/desk_catalog.c && sed -i '/^c_embed/,$d; s/desk_catalog.c/other.c/' $desk/BUCK && echo 'int other;' > $desk/other.c
lock_without_a_catalog|2|0 C sources|mkdir systems/demo_tally/counts/other && printf 'lock 1 tally.other 2\nhead 0 %064d\n' 0 > systems/demo_tally/counts/other/other.lock
lock_of_another_scope|1|the first line is not the base|change $desk/desk.lock 'lock 1 kiosk.desk 1' 'lock 1 kiosk.desk 2'
range_tightened|1|range-tightened|sed -i '7s/DESK_REQUEST_MAX/200/' $desk/desk_catalog.c && sed -i '3s/255/200/' $desk/desk.lock
range_widened|0| 0 findings|sed -i '7s/DESK_REQUEST_MAX/300/' $desk/desk_catalog.c && sed -i '3s/255/300/' $desk/desk.lock
entry_appended|0|with 17 entries|sed -i 's/^static const ev_entry .const desk_entries/const ev_entry desk_extra_entry = {.name = "desk.extra", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = 0};\n&/; s/&roll_present_entry}/\&roll_present_entry, \&desk_extra_entry}/' $desk/desk_catalog.c && bash "$evlock" write $desk
two_names_for_a_system|2|two names for systems/demo_tally|printf '\n[[application]]\nname = "other"\nroot = "apps/other"\nsystems = [{ name = "counting", root = "systems/demo_tally" }]\n' >> tools/evscopes.toml
two_systems_of_a_name|2|two systems kiosk|change tools/evscopes.toml '{ name = "tally", root = "systems/demo_tally" }' '{ name = "kiosk", root = "systems/demo_tally" }'
lock_below_tests|0|6 locks of the base|mkdir -p $probe/tests && cp $desk/desk.lock $probe/tests/desk.lock
E2
failed=0
bad() { echo "FAIL: $1" >&2; failed=1; }
wrong() { # wrong TEXT WORD...: a call that ends with exit 2 and says TEXT
  local text=$1 code=0
  shift
  (cd "$work/demo" && bash "$evlock" "$@") > "$work/said" 2>&1 || code=$?
  if [ "$code" != 2 ] || ! grep -qF -- "$text" "$work/said"; then bad "'$*': wanted exit 2 and '$text', got exit $code: $(head -n 2 "$work/said")"; fi
}
git -C "$work/demo" init -q -b base .
wrong "usage: evlock.sh"
wrong "usage: evlock.sh" lint
wrong "usage: evlock.sh" lint check grows
wrong "usage: evlock.sh" check base
wrong "usage: evlock.sh" write
wrong "usage: evlock.sh" write one two
RIGOR_GATE_DIR=/nonexistent-gate wrong "no gate directory" lint check grows base
calls=7
if [ ! -f "${RIGOR_GATE_DIR:-/data/simple-cache/gate-debt}/tools/catalogs.sh" ] || [ ! -x "${RIGOR_CLANG:-/data/simple-cache/gate-tc/llvm/bin/clang-19}" ]; then
  [ "$failed" = 0 ] || exit 1
  echo "test_evlock: $calls passed, $(wc -l < "$work/cases") skipped, 0 failed"
  exit 0
fi

while IFS='|' read -r name code text command; do printf '%s\0' "$name" "$code" "$text" "$command"; done < "$work/cases" |
  xargs -0 -n 4 -P "${1:-4}" bash -c 'try "$@"' try > "$work/failures" || failed=1
if [ -s "$work/failures" ]; then cat "$work/failures" >&2; failed=1; fi

(cd "$work/demo" && git add -A && git -c user.name=test -c user.email=test@localhost commit -qm base)
wrong "no such commit" lint check grows no-such-commit
for folder in lib/mod/no_such/catalog lib/mod/roll "$desk/desk.lock" . /; do wrong "has no lock file, or several" write "$folder"; done
calls=$((calls + 6))
while IFS= read -r lock; do # a lock that holds only its first line is written anew, byte for byte
  sed 1q "$work/demo/$lock" > "$work/first"
  cp "$work/demo/$lock" "$work/whole"
  cp "$work/first" "$work/demo/$lock"
  (cd "$work/demo" && bash "$evlock" write "$(dirname "$lock")") > "$work/said" 2>&1 || bad "write $lock: $(head -n 2 "$work/said")"
  cmp -s "$work/demo/$lock" "$work/whole" || bad "write $lock: not the lock of the sample tree"
  cp "$work/whole" "$work/demo/$lock"
  calls=$((calls + 1))
done < <(git -C "$work/demo" ls-files '*.lock')
: > "$work/demo/$desk/desk.lock"
wrong "is empty, as after a call with" write "$desk"
cp "$here/fixtures/demo/$desk/desk.lock" "$work/demo/$desk/desk.lock"
sed -i 's/"counter", .scalar/"count", .scalar/' "$work/demo/$counts/counts_catalog.c" # a finding: the lock stays
if (cd "$work/demo" && bash "$evlock" write "$counts") > "$work/said" 2>&1; then bad "write with a finding ends well"; fi
cmp -s "$work/demo/$counts/counts.lock" "$here/fixtures/demo/$counts/counts.lock" || bad "write with a finding changed the lock"
calls=$((calls + 2))
[ "$failed" = 0 ] || exit 1
echo "test_evlock: $((calls + $(wc -l < "$work/cases"))) passed, 0 failed"
