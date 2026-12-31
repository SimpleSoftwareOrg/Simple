#!/usr/bin/env bash
# startcopy with an invented program. A stand-in makes the box where a user may not make namespaces; the tests of
# the box itself need a real one. Usage: test_startcopy.sh [--no-box] BOXGATE KEYS
set -uo pipefail

no_box=0
while [ "$#" -gt 0 ] && [ "${1:-}" = "--no-box" ]; do
    no_box=1
    shift
done
if [ "$#" -ne 2 ]; then
    echo "usage: test_startcopy.sh [--no-box] BOXGATE KEYS" >&2
    exit 2
fi
BOXGATE="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
KEYS="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"
[ -x "$BOXGATE" ] || { echo "test_startcopy: not executable: $BOXGATE" >&2; exit 2; }
[ -x "$KEYS" ] || { echo "test_startcopy: not executable: $KEYS" >&2; exit 2; }

here="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
tool="$here/startcopy"
[ -f "$tool" ] || { echo "test_startcopy: no startcopy at $tool" >&2; exit 2; }
# shellcheck source=tools/testtime/until.sh
. "$here/../testtime/until.sh"

passed=0 failed=0 skipped=0 current="" number=0
ok() { passed=$((passed + 1)); }
bad() { failed=$((failed + 1)); printf 'FAIL: %s: %s\n' "$current" "$1" >&2; }
skip() { skipped=$((skipped + 1)); printf 'SKIP: %s: %s\n' "$current" "$1"; }
box_gone() { # a box test where no box can be opened: red with a clear word, or skipped with --no-box
    if [ "$no_box" -eq 1 ]; then skip "no pivot_root here, or a user may not make namespaces (--no-box)"; else bad "no pivot_root here, or a user may not make namespaces"; fi
}

work="$(mktemp -d "${TMPDIR:-/tmp}/startcopy-test.XXXXXX")"
trap 'chmod -R u+rwX -- "$work" 2>/dev/null || true; rm -rf -- "$work"' EXIT
bin="$work/bin"; mkdir -p "$bin"
BLOB="$(printf one | sha256sum | cut -d' ' -f1)"
OLD=$'first\nsecond\n'

# ---- fixtures ----

write_program() { # write_program [MORE] [END_CODE]; the invented program: report, then wait for TERM
    local more="${1:-}" end_code="${2:-0}"
    cat > "$room/program" <<'HEAD'
#!/usr/bin/env bash
state=state
HEAD
    printf 'end_code=%s\n' "$end_code" >> "$room/program"
    cat >> "$room/program" <<'BODY'
end() { printf 'ended\n' >> "$state/events.raw"; exit "$end_code"; }
trap end TERM
BODY
    printf '%s\n' "$more" >> "$room/program"
    cat >> "$room/program" <<'TAIL'
events=$(wc -c < "$state/events.raw" | tr -d ' ')
blobs=$(find "$state/blobs" -mindepth 1 -maxdepth 1 | wc -l | tr -d ' ')
secret=$(tr -d '\n' < "$state/login" | wc -c | tr -d ' ')
if [ -e /home ] || [ -e /run ] || [ -e /etc ]; then home=True; else home=False; fi
names=$(printenv | cut -d= -f1 | LC_ALL=C sort | tr '\n' ' ' | sed 's/ $//')
others=$(ls /proc | grep -cE '^[0-9]+$' || true)
[ "$others" -gt 6 ] && others=True || others=False
ways=$(sed -n 's/^[[:space:]]*\([^[:space:]]*\):.*/\1/p' /proc/net/dev | tr '\n' ' ' | sed 's/ $//')
{ printf 'events %s\n' "$events"; printf 'blobs %s\n' "$blobs"; printf 'secret %s\n' "$secret"
  printf 'home %s\n' "$home"; printf 'names %s\n' "$names"; printf 'others %s\n' "$others"; printf 'ways %s\n' "$ways"; } > "$state/answer.new"
mv "$state/answer.new" "$state/answer"
mkfifo hold
read -r _ <> hold # nobody writes: only the signal ends it
TAIL
    chmod +x "$room/program"
}

write_prove() {
    cat > "$room/prove" <<'EOF'
#!/usr/bin/env bash
events="$1/events.raw"
if grep -q broken "$events" 2>/dev/null; then echo torn >&2; exit 1; fi
size=$(wc -c < "$events" | tr -d ' ')
records=$(tr -cd '\n' < "$events" | wc -c | tr -d ' ')
skipped=$(grep -o newer "$events" 2>/dev/null | wc -l | tr -d ' ')
printf 'records=%s skipped=%s digest=%016x\n' "$records" "$skipped" "$size"
EOF
    chmod +x "$room/prove"
}

new_room() {
    room="$work/r$number"; number=$((number + 1))
    mkdir -p "$room/copy/blobs" "$room/trials"
    printf one > "$room/copy/blobs/$BLOB"
    state_copy
    write_program
    write_prove
    write_settings '^events '
    stand_in
}

state_copy() { # state_copy [REST] [DIGEST] [BLOBS]
    local rest="${1:-}" digest="${2:-}" blobs="${3:-1}"
    printf '%s%s' "$OLD" "$rest" > "$room/copy/events.raw"
    printf '%s' "${#OLD}" > "$room/copy/whole"
    [ -n "$digest" ] || digest="$(printf '%016x' "${#OLD}")"
    printf 'ok good=2026-01-01T00:00:00Z events=1 blobs=%s new_blobs=0 held=2 proof=same skipped=0 digest=%s\n' "$blobs" "$digest" > "$room/copy/STATUS"
}

stand_in() { # stand_in [END_SECONDS]: a box that is not closed; how long it waits for the end of the program
    printf '#!/usr/bin/env bash\nend_seconds=%s\n' "${1:-100}" > "$bin/unshare"
    cat >> "$bin/unshare" <<'EOF'
folder="${@: -1}"
cd "$folder/work" || exit 1
awk -v end_seconds="$end_seconds" '
    { sub(/END_SECONDS=100/, "END_SECONDS=" end_seconds) }
    /^closed_check\(\) \{/ { print "closed_check() { :; }"; skip=1; next }
    skip && /^\}/ { skip=0; next }
    !skip { print }
' ./startcopy > ./startcopy.open
chmod +x ./startcopy.open
exec ./startcopy.open inside
EOF
    chmod +x "$bin/unshare"
    printf '#!/bin/sh\n' > "$bin/pivot_root" # the open box does not call it, and not every machine has one
    chmod +x "$bin/pivot_root"
}

no_stand_in() { rm -f "$bin/unshare" "$bin/pivot_root"; }

# write_settings WANT [SECONDS] [WITHOUT] [MORE]: the settings for a trial
write_settings() {
    local want="$1" seconds="${2:-20}" without="${3:-}" more="${4:-}"
    local body="copy $room/copy"$'\n'"room $room/trials"$'\n'"record $room/record"$'\n'"bring $room/program"$'\n'
    body+="write state/login {secret}"$'\n'"start /usr/bin/bash program"$'\n'"ask cat state/answer"$'\n'
    body+="want '$want'"$'\n'"prove /usr/bin/bash $room/prove"$'\n'"seconds $seconds"$'\n'
    if [ "$without" = want ]; then body="$(printf '%s' "$body" | grep -v '^want ')"; fi
    if [ "$without" = want ] || [ -n "$more" ]; then body+="$more"; fi
    printf '%s' "$body" > "$room/settings"
}

run_tool() { # run_tool WANT [SECONDS] [WITHOUT] [MORE]; sets tool_output and tool_rc
    local want="${1:-^events }" seconds="${2:-20}" without="${3:-}" more="${4:-}"
    write_settings "$want" "$seconds" "$without" "$more"
    tool_output="$(STARTCOPY_BOXGATE="$BOXGATE" PATH="$bin:$PATH" "$tool" "$room/settings" 2>"$room/stderr")"
    tool_rc=$?
}

assert_fails() { # assert_fails WORDS [WANT] [SECONDS] [MORE]
    local words="$1" want="${2:-^events }" seconds="${3:-20}" more="${4:-}"
    run_tool "$want" "$seconds" "" "$more"
    if [ "$tool_rc" -ne 1 ] || [ "${tool_output:0:5}" != "FAIL " ]; then
        bad "wanted FAIL, got rc=$tool_rc: $tool_output"; return
    fi
    case "$tool_output" in *"$words"*) ok ;; *) bad "no '$words' in: $tool_output" ;; esac
}

wait_for() { # wait_for DESCRIPTION CMD...: polls CMD (with trailing args) until it is true
    local description="$1"; shift
    testtime_until "$@" && return 0
    bad "did not happen: $description"; return 1
}

real_box() {
    [ -n "$(PATH="$PATH:/usr/sbin:/sbin" type -P pivot_root)" ] && unshare --user --map-root-user --net true >/dev/null 2>&1
}

# ---- the cases, in the order of the old test ----

test_the_program_starts_from_the_whole_copy_and_the_copy_stays_as_it_is() {
    local before="$room/before"; mkdir -p "$before"; cp -r "$room/copy/." "$before/"
    local output; run_tool '^events 13$|^blobs 1$|^secret 64$'; output="$tool_output"
    if [ "$tool_rc" -ne 0 ]; then bad "rc=$tool_rc: $output"; return; fi
    local pattern='^ok at=[^ ]+Z good=2026-01-01T00:00:00Z events=13 new=6 blobs=1 held=2 digest=000000000000000d ready_ms=[0-9]+ lines=3 seconds=[0-9]+$'
    if [[ "$output" =~ $pattern ]]; then ok; else bad "wrong line: $output"; fi
    [ "$(cat "$room/record")" = "$output" ] && ok || bad "the record is not the line"
    diff -r --exclude=lock "$before" "$room/copy" >/dev/null 2>&1 && ok || bad "the copy changed"
}

test_a_program_that_does_not_come_up_fails_with_its_last_words() {
    write_program 'echo "cannot read event 7" >&2; exit 1'
    assert_fails "cannot read event 7"
}

test_a_wrong_answer_fails() {
    assert_fails "no wanted answer in 2 s: " '^run 1' 2
}

a_large_answer_is_read_to_its_end() { # the wanted line comes first, 200 KB behind it
    write_program 'yes "a line that nobody waits for" | head -c 200000 > more; { echo "events 13"; cat more; } > state/answer.new; mv state/answer.new state/answer
mkfifo hold; read -r _ <> hold'
    run_tool '^events 13$'
    if [ "$tool_rc" -eq 0 ] && [[ "$tool_output" == *" lines=1 "* ]]; then ok; else bad "rc=$tool_rc: $tool_output"; fi
}

a_missing_program_is_named_at_the_start() {
    local name few="$room/few"
    mkdir "$few"
    for name in bash env readlink dirname mount setpriv; do ln -s "$(type -P "$name")" "$few/$name"; done
    write_settings '^events '
    tool_output="$(STARTCOPY_BOXGATE="$BOXGATE" PATH="$few" "$tool" "$room/settings" 2>&1)"
    tool_rc=$?
    if [ "$tool_rc" -eq 2 ] && [ "$tool_output" = "startcopy: no program unshare on this machine" ]; then ok; else bad "rc=$tool_rc: $tool_output"; fi
}

test_a_bad_end_fails() {
    write_program "" 3
    assert_fails "ended with 3"
}

test_changed_old_events_are_seen() {
    write_program 'printf "FIRST" | dd of="$state/events.raw" conv=notrunc 2>/dev/null'
    assert_fails "changed old events"
}

test_events_that_nobody_can_open_afterwards_are_seen() {
    write_program 'printf broken >> "$state/events.raw"'
    assert_fails "cannot be opened"
    write_program 'printf newer >> "$state/events.raw"'
    assert_fails "cannot be opened"
}

test_a_copy_that_is_not_what_it_says_is_not_started() {
    state_copy "" "00000000000000ff"
    assert_fails "its STATUS says 00000000000000ff"
    state_copy
    printf '9000' > "$room/copy/whole"
    assert_fails "shorter"
    printf 'FAIL at=x good=y no way\n' > "$room/copy/STATUS"
    assert_fails "was not good"
}

test_a_copy_without_all_its_blobs_is_not_started() {
    state_copy "" "" 2
    assert_fails "the copy has 1 blobs, its STATUS says 2"
    state_copy
    printf two > "$room/copy/blobs/$BLOB"
    assert_fails "does not fit its name"
}

test_one_trial_at_a_time_and_only_its_own_folder_goes() {
    local mine="$room/trials/start-page/mine"; mkdir -p "$mine"
    ( flock 9; run_tool '^events ' > /dev/null; echo "$tool_rc" > "$room/rc" ) 9>"$room/trials/startcopy.lock"
    [ "$(cat "$room/rc")" = 3 ] && ok || bad "a second trial did not find the lock"
    [ -d "$mine" ] && ok || bad "another folder went"
    run_tool '^events ' > /dev/null
    [ "$tool_rc" -eq 0 ] && ok || bad "the trial after the lock failed: rc=$tool_rc"
}

test_a_folder_that_the_program_closed_goes_too() {
    write_program 'mkdir -p "$state/shut/in"; chmod 500 "$state/shut"'
    run_tool '^events ' > /dev/null
    [ "$tool_rc" -eq 0 ] && ok || bad "rc=$tool_rc"
}

test_it_waits_while_the_copy_is_at_work() {
    local real_flock lock_fd tool_pid
    real_flock="$(command -v flock)"
    printf '#!/usr/bin/env bash\n"%s" "$@" || { : > "%s/refused"; exit 1; }\n' "$real_flock" "$room" > "$bin/flock"
    chmod +x "$bin/flock"
    write_settings '^events '
    exec {lock_fd}>"$room/copy/lock"
    "$real_flock" "$lock_fd"
    STARTCOPY_BOXGATE="$BOXGATE" PATH="$bin:$PATH" "$tool" "$room/settings" {lock_fd}>&- > "$room/out" 2>&1 &
    tool_pid=$!
    wait_for "the copy's lock was refused once" test -e "$room/refused"
    [ ! -s "$room/out" ] && ok || bad "it did not wait: $(cat "$room/out")"
    exec {lock_fd}>&-
    wait "$tool_pid"
    [[ "$(cat "$room/out")" == ok\ * ]] && ok || bad "after the lock: $(cat "$room/out")"
    rm -f "$bin/flock"
}

test_a_signal_while_it_tidies_leaves_nothing() {
    write_program 'mkdir "$state/many"; for n in $(seq 1 2000); do : > "$state/many/$n"; done'
    write_settings '^events '
    STARTCOPY_BOXGATE="$BOXGATE" PATH="$bin:$PATH" "$tool" "$room/settings" > "$room/out" 2>/dev/null &
    local tool_pid=$!
    wait_for "the program started" test -e "$room/trials/startcopy.trial/work/state/answer"
    wait_for "it tidies" test ! -e "$room/trials/startcopy.trial/work/state/many"
    kill -TERM "$tool_pid" 2>/dev/null
    wait "$tool_pid" 2>/dev/null
    [[ "$(cat "$room/out")" == ok\ * ]] && ok || bad "not ok: $(cat "$room/out")"
    [ ! -e "$room/trials/startcopy.trial" ] && ok || bad "the trial is left"
}

test_a_signal_ends_all_of_it_and_is_written_down() {
    write_program 'trap "" TERM; echo $$ > "$state/pid"; mv "$state/pid" "$state/number"'
    write_settings '^events '
    STARTCOPY_BOXGATE="$BOXGATE" PATH="$bin:$PATH" "$tool" "$room/settings" > "$room/out" 2>/dev/null &
    local tool_pid=$!
    wait_for "the program started" test -e "$room/trials/startcopy.trial/work/state/number"
    local program_pid; program_pid="$(cat "$room/trials/startcopy.trial/work/state/number")"
    kill -TERM "$tool_pid" 2>/dev/null
    wait "$tool_pid" 2>/dev/null
    [[ "$(cat "$room/out")" == "FAIL at="*" ended by SIGTERM" ]] && ok || bad "not by signal: $(cat "$room/out")"
    [ "$(cat "$room/record")" = "$(cat "$room/out")" ] && ok || bad "the record is not the line"
    [ ! -e "$room/trials/startcopy.trial" ] && ok || bad "the trial is left"
    wait_for "the program ends" testtime_pid_gone "$program_pid"
}

test_wrong_settings_are_refused() {
    run_tool '^events ' 20 want > /dev/null
    grep -q "need a line want" "$room/stderr" && ok || bad "no missing-want note"
    run_tool '^events ' 20 "" "start again"$'\n' > /dev/null
    grep -q "stands twice" "$room/stderr" && ok || bad "no stands-twice note"
    run_tool '(' > /dev/null
    [ "$tool_rc" -eq 2 ] && ok || bad "a bad want is not exit 2"
    run_tool '^events ' 20 want "want ^events [0-9]"$'\n' > /dev/null
    grep -q "wrong number of words" "$room/stderr" && ok || bad "no wrong-words note"
}

test_the_box_shows_no_way_out_and_nothing_of_the_machine() {
    if ! real_box; then box_gone; return; fi
    no_stand_in
    write_settings '^home False$|^others False$|^ways lo$|^names HOME LANG( LC_CTYPE)? PATH( PWD)?( SHLVL)?( _)?$'
    local output; output="$(STARTCOPY_BOXGATE="$BOXGATE" "$tool" "$room/settings" 2>"$room/stderr")"
    tool_rc=$?
    if [ "$tool_rc" -ne 0 ]; then bad "rc=$tool_rc: $(cat "$room/stderr")"; return; fi
    [[ "$output" == *"lines=4 "* ]] && ok || bad "not lines=4: $output"
}

test_the_program_has_no_rights_and_no_keys() {
    if ! real_box; then box_gone; return; fi
    no_stand_in
    cat > "$room/program" <<'EOF'
#!/usr/bin/env bash
state=state
end() { printf 'ended\n' >> "$state/events.raw"; exit 0; }
trap end TERM
mount_rc=$(mount -o remount,bind,rw /usr 2>/dev/null; echo $?)
nested_rc=$(unshare --user --map-root-user --mount true 2>/dev/null; echo $?)
[ "$mount_rc" != 0 ] && mount_rc=True || mount_rc=False
[ "$nested_rc" != 0 ] && nested_rc=True || nested_rc=False
{ printf 'mount %s\nnested %s\n' "$mount_rc" "$nested_rc"; ./keys; } > "$state/answer"
mkfifo hold
read -r _ <> hold # nobody writes: only the signal ends it
EOF
    chmod +x "$room/program"
    write_settings '^mount True$|^nested True$|^keyctl \[-1, 1\]$'
    printf 'bring %s\n' "$KEYS" >> "$room/settings"
    local output; output="$(STARTCOPY_BOXGATE="$BOXGATE" "$tool" "$room/settings" 2>"$room/stderr")"
    tool_rc=$?
    if [ "$tool_rc" -ne 0 ]; then bad "rc=$tool_rc: $(cat "$room/stderr")"; return; fi
    [[ "$output" == *"lines=3 "* ]] && ok || bad "not lines=3: $output"
}

test_an_open_box_starts_nothing() {
    if ! real_box; then box_gone; return; fi
    no_stand_in
    local real_unshare; real_unshare="$(command -v unshare)"
    local left_out words
    for left_out in --net --pid; do
        cat > "$bin/unshare" <<EOF
#!/usr/bin/env bash
words=()
for one in "\$@"; do [ "\$one" = "$left_out" ] || words+=("\$one"); done
exec "$real_unshare" "\${words[@]}"
EOF
        chmod +x "$bin/unshare"
        words="the box is not closed: there is a network"
        [ "$left_out" = --pid ] && words="the box ended with"
        assert_fails "$words"
    done
    no_stand_in
}

test_a_box_that_shows_the_machine_starts_nothing() {
    if ! real_box; then box_gone; return; fi
    no_stand_in
    local output rc
    output="$(unshare --user --map-root-user --net "$tool" inside 2>&1)"
    rc=$?
    if [ "$rc" -eq 1 ] && [[ "$output" == *"not closed: it shows"* ]]; then ok; else bad "rc=$rc: $output"; fi
}

# ---- the new cases ----

a_copy_whose_blob_does_not_fit_its_name() {
    printf two > "$room/copy/blobs/$BLOB"
    assert_fails "does not fit its name"
}

a_settings_line_that_is_wrong() {
    run_tool '^events ' 20 "" "nonsense x"$'\n' > /dev/null
    grep -q "is no rule" "$room/stderr" && ok || bad "no unknown-rule note"
}

a_program_that_ignores_TERM() {
    stand_in 1
    write_program "trap '' TERM; echo \$\$ > '$room/stubborn'"
    local output; run_tool '^events '; output="$tool_output"
    if [ "$tool_rc" -ne 1 ] || [[ "$output" != *"no end"* ]]; then bad "rc=$tool_rc: $output"; else ok; fi
    kill -KILL "$(cat "$room/stubborn")" # a real box takes it along, the stand-in does not
    [ ! -e "$room/trials/startcopy.trial" ] && ok || bad "the trial is left"
}

two_trials_at_once() {
    local first_rc second_rc first_pid second_pid lock_fd
    exec {lock_fd}>"$room/trials/startcopy.lock"
    flock "$lock_fd"
    STARTCOPY_BOXGATE="$BOXGATE" PATH="$bin:$PATH" "$tool" "$room/settings" {lock_fd}>&- >/dev/null 2>&1 &
    first_pid=$!
    STARTCOPY_BOXGATE="$BOXGATE" PATH="$bin:$PATH" "$tool" "$room/settings" {lock_fd}>&- >/dev/null 2>&1 &
    second_pid=$!
    wait "$first_pid"
    first_rc=$?
    wait "$second_pid"
    second_rc=$?
    exec {lock_fd}>&-
    if [ "$first_rc" -eq 3 ] && [ "$second_rc" -eq 3 ]; then ok; else bad "first $first_rc, second $second_rc"; fi
}

a_missing_boxgate() {
    write_settings '^events '
    local output rc
    output="$(STARTCOPY_BOXGATE="/none" PATH="$bin:$PATH" "$tool" "$room/settings" 2>&1)"
    rc=$?
    if [ "$rc" -eq 2 ] && [[ "$output" == *"no boxgate"* ]]; then ok; else bad "rc=$rc: $output"; fi
}

each_refused_system_call_tried_from_inside_the_box() {
    if ! real_box; then box_gone; return; fi
    no_stand_in
    cat > "$room/program" <<'EOF'
#!/usr/bin/env bash
state=state
end() { printf 'ended\n' >> "$state/events.raw"; exit 0; }
trap end TERM
./keys > "$state/answer"
mkfifo hold
read -r _ <> hold # nobody writes: only the signal ends it
EOF
    chmod +x "$room/program"
    write_settings '^add_key \[-1, 1\]$|^request_key \[-1, 1\]$|^keyctl \[-1, 1\]$'
    printf 'bring %s\n' "$KEYS" >> "$room/settings"
    local output; output="$(STARTCOPY_BOXGATE="$BOXGATE" "$tool" "$room/settings" 2>"$room/stderr")"
    tool_rc=$?
    if [ "$tool_rc" -ne 0 ]; then bad "rc=$tool_rc: $(cat "$room/stderr")"; return; fi
    [[ "$output" == *"lines=3 "* ]] && ok || bad "not lines=3: $output"
}

the_program_in_the_box_holds_no_lock_descriptor() {
    if ! real_box; then box_gone; return; fi
    no_stand_in
    cat > "$room/program" <<'EOF'
#!/usr/bin/env bash
state=state
end() { printf 'ended\n' >> "$state/events.raw"; exit 0; }
trap end TERM
locks=$(ls -l /proc/$$/fd 2>/dev/null | grep -c 'lock' || true)
printf 'locks %s\n' "$locks" > "$state/answer"
mkfifo hold
read -r _ <> hold # nobody writes: only the signal ends it
EOF
    chmod +x "$room/program"
    write_settings '^locks 0$'
    local output
    output="$(STARTCOPY_BOXGATE="$BOXGATE" "$tool" "$room/settings" 2>"$room/stderr")"
    tool_rc=$?
    if [ "$tool_rc" -ne 0 ]; then bad "rc=$tool_rc: $(cat "$room/stderr")"; return; fi
    [[ "$output" == *"lines=1 "* ]] && ok || bad "not lines=1: $output"
}

a_program_cannot_say_ok_for_the_box() { # it writes into the box's own output, before and after the end
    if ! real_box; then box_gone; return; fi
    no_stand_in
    cat > "$room/program" <<'EOF'
#!/usr/bin/env bash
forge() { : > /proc/1/fd/1; printf 'ok 1 1\n' >> /proc/1/fd/1; }
trap '' TERM
echo nothing > state/answer
while :; do forge; done
EOF
    sed 's/END_SECONDS=100/END_SECONDS=1/' "$tool" > "$room/quick"
    chmod +x "$room/quick"
    write_settings '^events ' 1
    local output rc
    output="$(STARTCOPY_BOXGATE="$BOXGATE" "$room/quick" "$room/settings" 2>"$room/stderr")"
    rc=$?
    if [ "$rc" -eq 1 ] && [[ "$output" == FAIL\ * ]]; then ok; else bad "rc=$rc: $output"; fi
}

boxgate_says_what_is_missing_without_an_error_stream() {
    local missing_rc closed_rc
    "$BOXGATE" /no/such/program 2> /dev/null
    missing_rc=$?
    "$BOXGATE" /no/such/program 2>&-
    closed_rc=$?
    if [ "$missing_rc" -eq 127 ] && [ "$closed_rc" -eq 127 ]; then ok; else bad "$missing_rc, and $closed_rc without stderr"; fi
}

an_open_pipe_makes_the_box_refuse() { # the closing of descriptors is taken out: the check in the box is the second line
    if ! real_box; then box_gone; return; fi
    no_stand_in
    write_settings '^events '
    sed 's/^close_fds() {.*/close_fds() { return 0/' "$tool" > "$room/leaky"
    chmod +x "$room/leaky"
    local output rc
    output="$(STARTCOPY_BOXGATE="$BOXGATE" "$room/leaky" "$room/settings" 7> >(cat >/dev/null) 2>"$room/stderr")"
    rc=$?
    if [ "$rc" -eq 1 ] && [[ "$output" == *"it has open descriptors:"*" 7"* ]]; then ok; else bad "rc=$rc: $output"; fi
}

a_box_that_ends_without_a_line_reports_its_true_code() {
    cat > "$bin/unshare" <<'EOF'
#!/usr/bin/env bash
exit 42
EOF
    chmod +x "$bin/unshare"
    run_tool '^events '
    if [ "$tool_rc" -ne 1 ] || [[ "$tool_output" != *"the box ended with 42"* ]]; then
        bad "wanted 'the box ended with 42', got rc=$tool_rc: $tool_output"
    else ok; fi
}

a_want_that_begins_with_a_dash_is_read_as_a_pattern() {
    cat > "$room/program" <<'EOF'
#!/usr/bin/env bash
state=state
end() { printf 'ended\n' >> "$state/events.raw"; exit 0; }
trap end TERM
printf -- '-marker\n' > "$state/answer"
mkfifo hold
read -r _ <> hold # nobody writes: only the signal ends it
EOF
    chmod +x "$room/program"
    run_tool '-marker'
    if [ "$tool_rc" -ne 0 ]; then bad "rc=$tool_rc: $tool_output"; return; fi
    [[ "$tool_output" == *"lines=1 "* ]] && ok || bad "not lines=1: $tool_output"
}

a_want_that_is_not_a_posix_expression_is_refused() {
    write_settings '\d+'
    local output
    output="$(STARTCOPY_BOXGATE="$BOXGATE" PATH="$bin:$PATH" "$tool" "$room/settings" 2>"$room/stderr")"
    tool_rc=$?
    if [ "$tool_rc" -eq 2 ] && grep -q "uses a word this pattern does not know" "$room/stderr"; then
        ok
    else
        bad "rc=$tool_rc: $(cat "$room/stderr")"
    fi
}

a_signal_before_the_group_is_made_still_ends_the_box() {
    cat > "$bin/setsid" <<EOF
#!/usr/bin/env bash
folder="\${@: -1}"
echo \$\$ > "\$folder/../slowpid"
exec tail --pid=$$ -f /dev/null
EOF
    chmod +x "$bin/setsid"
    write_settings '^events '
    STARTCOPY_BOXGATE="$BOXGATE" PATH="$bin:$PATH" "$tool" "$room/settings" > "$room/out" 2>/dev/null &
    local tool_pid=$!
    wait_for "the slow setsid started" test -e "$room/trials/slowpid"
    kill -TERM "$tool_pid" 2>/dev/null
    wait "$tool_pid" 2>/dev/null
    [[ "$(cat "$room/out")" == "FAIL at="*" ended by SIGTERM" ]] && ok || bad "not by signal: $(cat "$room/out")"
    [ ! -e "$room/trials/startcopy.trial" ] && ok || bad "the trial is left"
    local slowpid
    slowpid="$(cat "$room/trials/slowpid")"
    wait_for "the slow setsid ends" testtime_pid_gone "$slowpid"
}

# ---- run them in order ----

for case_name in \
    test_the_program_starts_from_the_whole_copy_and_the_copy_stays_as_it_is \
    test_a_program_that_does_not_come_up_fails_with_its_last_words \
    test_a_wrong_answer_fails \
    a_large_answer_is_read_to_its_end \
    a_missing_program_is_named_at_the_start \
    test_a_bad_end_fails \
    test_changed_old_events_are_seen \
    test_events_that_nobody_can_open_afterwards_are_seen \
    test_a_copy_that_is_not_what_it_says_is_not_started \
    test_a_copy_without_all_its_blobs_is_not_started \
    test_one_trial_at_a_time_and_only_its_own_folder_goes \
    test_a_folder_that_the_program_closed_goes_too \
    test_it_waits_while_the_copy_is_at_work \
    test_a_signal_while_it_tidies_leaves_nothing \
    test_a_signal_ends_all_of_it_and_is_written_down \
    test_wrong_settings_are_refused \
    test_the_box_shows_no_way_out_and_nothing_of_the_machine \
    test_the_program_has_no_rights_and_no_keys \
    test_an_open_box_starts_nothing \
    test_a_box_that_shows_the_machine_starts_nothing \
    a_copy_whose_blob_does_not_fit_its_name \
    a_settings_line_that_is_wrong \
    a_program_that_ignores_TERM \
    two_trials_at_once \
    a_missing_boxgate \
    each_refused_system_call_tried_from_inside_the_box \
    the_program_in_the_box_holds_no_lock_descriptor \
    an_open_pipe_makes_the_box_refuse \
    a_program_cannot_say_ok_for_the_box \
    boxgate_says_what_is_missing_without_an_error_stream \
    a_box_that_ends_without_a_line_reports_its_true_code \
    a_want_that_begins_with_a_dash_is_read_as_a_pattern \
    a_want_that_is_not_a_posix_expression_is_refused \
    a_signal_before_the_group_is_made_still_ends_the_box \
    ; do
    new_room
    current="$case_name"
    "$case_name"
done

if [ "$skipped" -gt 0 ]; then
    printf 'test_startcopy: %d passed, %d skipped, %d failed\n' "$passed" "$skipped" "$failed"
else
    printf 'test_startcopy: %d passed, %d failed\n' "$passed" "$failed"
fi
[ "$failed" -eq 0 ]
