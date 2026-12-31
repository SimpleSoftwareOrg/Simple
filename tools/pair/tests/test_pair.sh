#!/usr/bin/env bash
# test_pair.sh: exercise tools/pair/pair.sh with stand-ins for systemd, curl, proc, and file_test.
set -euo pipefail
export LC_ALL=C

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)"
PAIR_SH="$(cd "$HERE/.." && pwd -P)/pair.sh"
TMP="$(mktemp -d "${TMPDIR:-/tmp}/test_pair.XXXXXX")"
trap 'rm -rf -- "$TMP"' EXIT
SMALL_CASES="$TMP/small.tsv"
cat >"$SMALL_CASES" <<'EOF'
write	cash add	tools/call	{"name":"cash","arguments":{"action":"add","direction":"in","amount":500,"date":"2026-11-20","kind":"opening","counterparty":"Float","note":"made up"}}
read	tools/list	tools/list	{}
read	people list	tools/call	{"name":"people","arguments":{"action":"list"}}
read	sync status	tools/call	{"name":"sync","arguments":{"action":"status"}}
EOF

PASSED=0
FAILED=0

pass() { PASSED=$((PASSED + 1)); printf 'ok: %s\n' "$1"; }
fail() { FAILED=$((FAILED + 1)); printf 'FAIL: %s: %s\n' "$1" "$2"; }

expect_eq() {
  local name="$1" want="$2" got="$3"
  if [[ "$want" == "$got" ]]; then pass "$name"; else fail "$name" "want '$want', got '$got'"; fi
}

expect_has() {
  local name="$1" needle="$2" hay="$3"
  if printf '%s' "$hay" | grep -qF -- "$needle"; then pass "$name"; else fail "$name" "missing '$needle' in: $hay"; fi
}

expect_clean() {
  local name="$1" fx="$2" leftovers=""
  [[ -e "$fx/place" ]] && leftovers+=" place"
  [[ -e "$fx/var/club-pair-clubd" ]] && leftovers+=" clubd_state"
  [[ -e "$fx/var/club-pair-club_host" ]] && leftovers+=" host_state"
  if [[ -z "$leftovers" ]]; then pass "$name"; else fail "$name" "left behind:$leftovers"; fi
}

make_fixture() {
  local fx="$1" digest status_extra="${2:-}"
  mkdir -p -- "$fx/bin" "$fx/var" "$fx/proc/101/fd" "$fx/proc/101/net" "$fx/proc/102/fd" "$fx/proc/102/net" \
    "$fx/ans/clubd" "$fx/ans/club_host" "$fx/journal" "$fx/logs"
  printf 'fake-clubd\n' >"$fx/clubd"; chmod +x "$fx/clubd"
  printf 'fake-host\n' >"$fx/club_host"; chmod +x "$fx/club_host"
  printf 'fake-so\n' >"$fx/club.so"
  printf 'events\n' >"$fx/events.raw"
  digest="$(sha256sum <"$fx/club.so" | cut -d' ' -f1)"
  printf '%s' "$digest" >"$fx/digest"
  cat >"$fx/file_test" <<'EOF'
#!/usr/bin/bash
set -euo pipefail
for f in "$CLUB_APP_FOLDER"/*.so; do
  b="${f##*/}"
  printf 'the application is app-%s\n' "${b:0:12}" >&2
  exit 0
done
exit 1
EOF
  chmod +x "$fx/file_test"
  cat >"$fx/bin/systemctl" <<EOF
#!/usr/bin/bash
set -euo pipefail
printf '%s\n' "\$*" >>"$fx/logs/systemctl"
cmd="\$1"
[[ ! -f "$fx/fail_\$cmd\${3:-}" && ( "\$cmd" != stop || ! -f "$fx/fail_stop" ) ]] || exit 1
case "\$cmd" in
  reset-failed) echo "Failed to reset failed state of unit \$2.service: Unit \$2.service not loaded." >&2; exit 1 ;;
  stop)
    unit="\$2"
    printf 'stopped %s\n' "\$unit" >>"$fx/logs/stopped"
    exit 0 ;;
  show)
    prop="\$3"; unit="\$5"
    case "\$prop" in
      MainPID) [[ "\$unit" == "club-pair-clubd" ]] && echo 101 || echo 102 ;;
      ActiveState)
        if [[ -f "$fx/state_\$unit" ]]; then cat "$fx/state_\$unit"; else echo active; fi ;;
      Result)
        if [[ -f "$fx/result_\$unit" ]]; then cat "$fx/result_\$unit"; else echo success; fi ;;
    esac ;;
  *) exit 1 ;;
esac
EOF
  chmod +x "$fx/bin/systemctl"
  cat >"$fx/bin/systemd-run" <<EOF
#!/usr/bin/bash
set -euo pipefail
unit=""
for a in "\$@"; do [[ "\$a" == --unit=* ]] && unit="\${a#--unit=}"; done
printf '%s\n' "\$unit" >>"$fx/logs/started"
if [[ "\$unit" == "club-pair-club_host" ]]; then
  d="\$(cat "$fx/digest")"
  if [[ ! -f "$fx/skip_app_file" ]]; then
    printf 'application 1\nstate serving\nrunning %s\n' "\$d" >"$fx/var/club-pair-club_host/application"
    chmod 0600 "$fx/var/club-pair-club_host/application"
  fi
fi
EOF
  chmod +x "$fx/bin/systemd-run"
  cat >"$fx/bin/journalctl" <<EOF
#!/usr/bin/bash
set -euo pipefail
if [[ -f "$fx/journal/msg" ]]; then cat "$fx/journal/msg"; fi
EOF
  chmod +x "$fx/bin/journalctl"
  cat >"$fx/bin/sleep_stub" <<EOF
#!/usr/bin/bash
printf '%s\n' "\$1" >>"$fx/logs/sleeps"
EOF
  chmod +x "$fx/bin/sleep_stub"
  cat >"$fx/bin/stat" <<EOF
#!/usr/bin/bash
if [[ "\${1:-}" == "-c" && "\${2:-}" == "%u" && "\${4:-}" == */proc/*/mem ]]; then
  if [[ -f "$fx/mem_readable" ]]; then echo 65534; else echo 0; fi
  exit 0
fi
exec /usr/bin/stat "\$@"
EOF
  chmod +x "$fx/bin/stat"
  cat >"$fx/bin/curl" <<EOF
#!/usr/bin/bash
set -euo pipefail
out="" url="" data=""
while (( \$# > 0 )); do
  case "\$1" in
    -o) out="\$2"; shift 2 ;;
    --data-binary) data="\$2"; shift 2 ;;
    http://*) url="\$1"; shift ;;
    *) shift ;;
  esac
done
svc="club_host"
[[ "\$url" == *":18437/"* ]] && svc="clubd"
if [[ "\$data" == *'"method":"tools/call"'* ]]; then
  t="\${data#*\"name\":\"}"
  nm="\${t%%\"*}"
  t="\${data#*\"action\":\"}"
  act="\${t%%\"*}"
  key="\${nm}_\${act}"
else
  key="tools_list"
fi
cnt_file="$fx/logs/cnt_\${svc}_\${key}"
n=0; [[ -f "\$cnt_file" ]] && n="\$(cat "\$cnt_file")"
n=\$((n + 1)); printf '%d' "\$n" >"\$cnt_file"
if [[ -f "$fx/signal_on_\${key}" && "\$svc" == "clubd" ]]; then
  kill -TERM "\$PAIR_TEST_PID" 2>/dev/null || true
  exit 1
fi
if [[ -f "$fx/ans/\$svc/\${key}.fail" ]]; then exit 7; fi
if [[ -f "$fx/ans/\$svc/\${key}.body" ]]; then
  cp -- "$fx/ans/\$svc/\${key}.body" "\$out"
else
  printf '{"jsonrpc":"2.0","id":1,"result":{"ok":true,"k":"%s"}}\n' "\$key" >"\$out"
fi
if [[ -f "$fx/ans/\$svc/\${key}.code" ]]; then cat "$fx/ans/\$svc/\${key}.code"; else printf '200'; fi
EOF
  chmod +x "$fx/bin/curl"
  local pid port hex_port
  for pid in 101 102; do
    port=18437; hex_port="4805"
    if [[ "$pid" == "102" ]]; then port=18438; hex_port="4806"; fi
    cat >"$fx/proc/$pid/status" <<EOF
Name:	fake
Umask:	0077
NoNewPrivs:	1
Seccomp:	2
Threads:	2
SigBlk:	0000000000000000
SigIgn:	0000000000001000
SigCgt:	0000000000000000
CapInh:	0000000000000000
CapPrm:	0000000000000000
CapEff:	0000000000000000
CapBnd:	0000000000000000
CapAmb:	0000000000000000
${status_extra}
EOF
    : >"$fx/proc/$pid/mem"
    printf '00400000-00500000 r-xp 00000000 00:00 0 fake\n00600000-00700000 rw-p 00000000 00:00 0 [heap]\n' >"$fx/proc/$pid/maps"
    printf 'Limit Soft Hard Units\nMax open files 128 128 files\n' >"$fx/proc/$pid/limits"
    ln -s "socket:[900${pid}]" "$fx/proc/$pid/fd/3"
    printf '  sl local_address rem_address st tx_queue rx_queue tr tm->when retrnsmt uid timeout inode\n' >"$fx/proc/$pid/net/tcp"
    printf '   0: 0100007F:%s 00000000:0000 0A 00000000:00000000 00:00000000 00000000 65534 0 900%s 1\n' "$hex_port" "$pid" >>"$fx/proc/$pid/net/tcp"
    printf '  sl local_address rem_address st tx_queue rx_queue tr tm->when retrnsmt uid timeout inode\n' >"$fx/proc/$pid/net/tcp6"
  done
}

run_pair() {
  local fx="$1" awk_bin="${2:-awk}" now="${3:-100}" pauses="${4:-2}" cases="${5:-$SMALL_CASES}" rc=0
  PATH="$fx/bin:$PATH" PAIR_PLACE="$fx/place" PAIR_STATE_ROOT="$fx/var" PAIR_PROC_ROOT="$fx/proc" \
  PAIR_CURL="$fx/bin/curl" PAIR_SYSTEMCTL="$fx/bin/systemctl" PAIR_SYSTEMD_RUN="$fx/bin/systemd-run" \
  PAIR_JOURNALCTL="$fx/bin/journalctl" PAIR_SLEEP_CMD="$fx/bin/sleep_stub" PAIR_CASES="$cases" \
  PAIR_AWK="$awk_bin" PAIR_CHOWN=0 PAIR_NOW="$now" PAIR_READY_TRIES=5 PAIR_READY_PAUSE=0 \
  PAIR_SETTLE_PAUSE=0 PAIR_PAUSES="$pauses" \
  bash "$PAIR_SH" "$fx/clubd" "$fx/club_host" "$fx/club.so" "$fx/events.raw" "$fx/file_test" \
    >"$fx/out" 2>"$fx/err" || rc=$?
  printf '%d' "$rc"
}

REAL_CASES="$(cd "$HERE/.." && pwd -P)/cases.tsv"

# 1. Identical answers and processes -> 0 (with both mawk and gawk)
fx="$TMP/same"; make_fixture "$fx"
rc="$(run_pair "$fx" mawk 100 2 "$REAL_CASES")"
expect_eq "same (mawk) exit" "0" "$rc"
expect_has "same (mawk) summary" "the same," "$(cat "$fx/out")"
expect_has "same (mawk) counts" "42 requests," "$(cat "$fx/out")"
expect_has "same (mawk) looks" "17 looks at the processes" "$(cat "$fx/out")"
expect_clean "same (mawk) cleanup" "$fx"
rc="$(run_pair "$fx" gawk 100 2 "$REAL_CASES")"
expect_eq "same (gawk) exit" "0" "$rc"

# 2. Hour-boundary wait when rest < 60, no wait when rest >= 60
fx="$TMP/hour"; make_fixture "$fx"
rc="$(run_pair "$fx" awk 3580 0)"
expect_eq "hour wait exit" "0" "$rc"
expect_eq "hour wait slept 20" "20" "$(cat "$fx/logs/sleeps")"
fx="$TMP/nohour"; make_fixture "$fx"
rc="$(run_pair "$fx" awk 100 0)"
expect_eq "no hour wait exit" "0" "$rc"
[[ ! -s "$fx/logs/sleeps" ]] && pass "no hour wait no sleep" || fail "no hour wait no sleep" "$(cat "$fx/logs/sleeps")"

# 3. Another word in one answer -> 1
fx="$TMP/word"; make_fixture "$fx"
printf '{"jsonrpc":"2.0","id":1,"result":{"ok":true,"k":"diff"}}\n' >"$fx/ans/club_host/people_list.body"
rc="$(run_pair "$fx")"
expect_eq "word diff exit" "1" "$rc"
expect_has "word diff msg" "DIFFERENT: the answer to people list, status 200 and 200" "$(cat "$fx/out")"
expect_clean "word diff cleanup" "$fx"

# 4. Another minute by one (across midnight) -> 0
fx="$TMP/min1"; make_fixture "$fx"
printf '{"t":"2026-12-30 23:59"}\n' >"$fx/ans/clubd/sync_status.body"
printf '{"t":"2026-12-31 00:01"}\n' >"$fx/ans/club_host/sync_status.body"
rc="$(run_pair "$fx")"
expect_eq "minute +2 midnight exit" "0" "$rc"

# 5. Another minute by three -> 1
fx="$TMP/min3"; make_fixture "$fx"
printf '{"t":"2026-12-30 16:11"}\n' >"$fx/ans/clubd/sync_status.body"
printf '{"t":"2026-12-30 16:14"}\n' >"$fx/ans/club_host/sync_status.body"
rc="$(run_pair "$fx")"
expect_eq "minute +3 exit" "1" "$rc"
expect_has "minute +3 msg" "DIFFERENT: the answer to sync status" "$(cat "$fx/out")"

# 6. Invalid date timestamp -> 1
fx="$TMP/baddate"; make_fixture "$fx"
printf '{"t":"2026-02-30 12:00"}\n' >"$fx/ans/clubd/sync_status.body"
printf '{"t":"2026-02-30 12:01"}\n' >"$fx/ans/club_host/sync_status.body"
rc="$(run_pair "$fx")"
expect_eq "invalid date exit" "1" "$rc"

# 7. Missing trailing newline difference -> 1
fx="$TMP/nonl"; make_fixture "$fx"
printf '{"ok":true}' >"$fx/ans/clubd/sync_status.body"
printf '{"ok":true}\n' >"$fx/ans/club_host/sync_status.body"
rc="$(run_pair "$fx")"
expect_eq "trailing newline diff exit" "1" "$rc"

# 8. One answer missing (curl fails) -> 1
fx="$TMP/miss1"; make_fixture "$fx"
: >"$fx/ans/club_host/people_list.fail"
rc="$(run_pair "$fx")"
expect_eq "one answer missing exit" "1" "$rc"
expect_has "one answer missing msg" "status 200 and 0" "$(cat "$fx/out")"
expect_clean "one answer missing cleanup" "$fx"

# 9. Both answers missing -> 1 (must not agree on 0 == 0)
fx="$TMP/miss2"; make_fixture "$fx"
: >"$fx/ans/clubd/people_list.fail"
: >"$fx/ans/club_host/people_list.fail"
rc="$(run_pair "$fx")"
expect_eq "both answers missing exit" "1" "$rc"
expect_has "both answers missing msg" "status 0 and 0" "$(cat "$fx/out")"

# 10. Exactly 12 refused -> 0; 13 refused -> 1
refused_keys=(calendar_upcoming calendar_find people_list sync_status money_get money_list money_list_costs pos_list_products reservations_list shifts_list cash_list cash_summary)
fx="$TMP/ref12"; make_fixture "$fx"
for k in "${refused_keys[@]}"; do
  printf '{"isError":true}\n' >"$fx/ans/clubd/${k}.body"
  printf '{"isError":true}\n' >"$fx/ans/club_host/${k}.body"
done
rc="$(run_pair "$fx" awk 100 0 "$REAL_CASES")"
expect_eq "12 refused exit" "0" "$rc"
expect_has "12 refused msg" "12 refused by both" "$(cat "$fx/out")"

fx="$TMP/ref13"; make_fixture "$fx"
for k in "${refused_keys[@]}" cash_balance; do
  printf '{"isError":true}\n' >"$fx/ans/clubd/${k}.body"
  printf '{"isError":true}\n' >"$fx/ans/club_host/${k}.body"
done
rc="$(run_pair "$fx" awk 100 0 "$REAL_CASES")"
expect_eq "13 refused exit" "1" "$rc"
expect_has "13 refused msg" "both refuse 13 requests, at most 12 may be" "$(cat "$fx/out")"

# 11. Another line in /proc/PID/status -> 1; readable mem -> 1
fx="$TMP/status"; make_fixture "$fx"
sed -i 's/Threads:\t2/Threads:\t3/' "$fx/proc/102/status"
rc="$(run_pair "$fx")"
expect_eq "status diff exit" "1" "$rc"
expect_has "status diff msg" "DIFFERENT: Threads: clubd 2, club_host 3" "$(cat "$fx/out")"
fx="$TMP/memread"; make_fixture "$fx"
: >"$fx/mem_readable"
rc="$(run_pair "$fx")"
expect_eq "mem readable exit" "1" "$rc"
expect_has "mem readable msg" "its memory can be read of club_host is True and must be False" "$(cat "$fx/out")"

# 12. Service ends early -> stops immediately, no 600 tries
fx="$TMP/early"; make_fixture "$fx"
: >"$fx/ans/club_host/tools_list.fail"
printf 'failed\n' >"$fx/state_club-pair-club_host"
printf 'boom early\n' >"$fx/journal/msg"
rc="$(run_pair "$fx")"
expect_eq "early exit code" "1" "$rc"
expect_has "early exit msg" "DIFFERENT: club_host does not answer: boom early" "$(cat "$fx/out")"
expect_eq "early exit tries" "1" "$(cat "$fx/logs/cnt_club_host_tools_list")"
expect_clean "early exit cleanup" "$fx"

# 13. Large club.so (>= 14 MiB) -> warning, exit 0
fx="$TMP/large"; make_fixture "$fx"
truncate -s 14680064 "$fx/club.so"
sha256sum <"$fx/club.so" | cut -d' ' -f1 | tr -d '\n' >"$fx/digest"
rc="$(run_pair "$fx")"
expect_eq "large file exit" "0" "$rc"
expect_has "large file warn" "::warning::club.so has 14680064 bytes" "$(cat "$fx/out")"

# 14. Missing / wrong application file -> 1
fx="$TMP/noapp"; make_fixture "$fx"
: >"$fx/skip_app_file"
rc="$(run_pair "$fx")"
expect_eq "missing app file exit" "1" "$rc"
expect_has "missing app file msg" "club_host keeps no ('application', '0o100600')" "$(cat "$fx/out")"

fx="$TMP/badapp"; make_fixture "$fx"
cat >"$fx/bin/systemd-run" <<EOF
#!/usr/bin/bash
unit=""
for a in "\$@"; do [[ "\$a" == --unit=* ]] && unit="\${a#--unit=}"; done
if [[ "\$unit" == "club-pair-club_host" ]]; then
  printf 'application 1\nstate serving\nrunning deadbeef\n' >"$fx/var/club-pair-club_host/application"
  chmod 0600 "$fx/var/club-pair-club_host/application"
fi
EOF
chmod +x "$fx/bin/systemd-run"
rc="$(run_pair "$fx")"
expect_eq "bad app file exit" "1" "$rc"
expect_has "bad app file msg" "does not say that it serves" "$(cat "$fx/out")"

# 15. Secret leaked in journal -> 1; bad Result -> 1
fx="$TMP/leak"; make_fixture "$fx"
printf 'oops madeup-9Pz13BvCuy-7Qe91LmZ\n' >"$fx/journal/msg"
rc="$(run_pair "$fx")"
expect_eq "secret leak exit" "1" "$rc"
expect_has "secret leak msg" "writes a secret into its log" "$(cat "$fx/out")"

fx="$TMP/badres"; make_fixture "$fx"
printf 'exit-code\n' >"$fx/result_club-pair-club_host"
rc="$(run_pair "$fx")"
expect_eq "bad result exit" "1" "$rc"
expect_has "bad result msg" "club_host ends with exit-code" "$(cat "$fx/out")"

# 16. Pages test fails when marker lacks trailing newline -> 1
fx="$TMP/pagenl"; make_fixture "$fx"
cat >"$fx/file_test" <<'EOF'
#!/usr/bin/bash
for f in "$CLUB_APP_FOLDER"/*.so; do
  b="${f##*/}"
  printf 'the application is app-%s' "${b:0:12}" >&2
  exit 0
done
EOF
chmod +x "$fx/file_test"
rc="$(run_pair "$fx")"
expect_eq "pages missing nl exit" "1" "$rc"
expect_has "pages missing nl msg" "DIFFERENT: the pages, exit 0" "$(cat "$fx/out")"

# 17. Signal in the middle -> stops services and leaves nothing behind
fx="$TMP/sig"; make_fixture "$fx"
: >"$fx/signal_on_people_list"
rc=0
PATH="$fx/bin:$PATH" PAIR_PLACE="$fx/place" PAIR_STATE_ROOT="$fx/var" PAIR_PROC_ROOT="$fx/proc" \
PAIR_CURL="$fx/bin/curl" PAIR_SYSTEMCTL="$fx/bin/systemctl" PAIR_SYSTEMD_RUN="$fx/bin/systemd-run" \
PAIR_JOURNALCTL="$fx/bin/journalctl" PAIR_SLEEP_CMD="$fx/bin/sleep_stub" PAIR_CASES="$SMALL_CASES" \
PAIR_CHOWN=0 PAIR_NOW=100 PAIR_READY_TRIES=5 PAIR_READY_PAUSE=0 PAIR_SETTLE_PAUSE=0 PAIR_PAUSES=0 \
bash -c 'export PAIR_TEST_PID=$$; exec bash "$1" "$2" "$3" "$4" "$5" "$6"' _ \
  "$PAIR_SH" "$fx/clubd" "$fx/club_host" "$fx/club.so" "$fx/events.raw" "$fx/file_test" \
  >"$fx/out" 2>"$fx/err" || rc=$?
expect_eq "signal exit 143" "143" "$rc"
expect_clean "signal cleanup" "$fx"
expect_has "signal stopped clubd" "stopped club-pair-clubd" "$(cat "$fx/logs/stopped")"
expect_has "signal stopped host" "stopped club-pair-club_host" "$(cat "$fx/logs/stopped")"

# 18. Bad argument count -> 2
rc=0; bash "$PAIR_SH" a b >"$TMP/arg.out" 2>"$TMP/arg.err" || rc=$?
expect_eq "bad argc exit" "2" "$rc"

# 19. Bad cases.tsv rejected by jq at startup -> 2
bad_dir="$TMP/badcases"; mkdir -p -- "$bad_dir"
cases_tests=(
  "empty:"
  "no_nl:read	x	tools/list	{}"
  "3cols:read	x	tools/list"$'\n'
  "5cols:read	x	tools/list	{}	extra"$'\n'
  "bad_kind:delete	x	tools/list	{}"$'\n'
  "empty_name:read		tools/list	{}"$'\n'
  "bad_json:read	x	tools/list	{"$'\n'
  "two_json:read	x	tools/list	{} {}"$'\n'
  "array_json:read	x	tools/list	[]"$'\n'
  "crlf:read	x	tools/list	{}"$'\r\n'
)
for item in "${cases_tests[@]}"; do
  label="${item%%:*}"; body="${item#*:}"
  printf '%s' "$body" >"$bad_dir/$label.tsv"
  rc=0
  PAIR_CASES="$bad_dir/$label.tsv" bash "$PAIR_SH" a b c d e >"$bad_dir/$label.out" 2>"$bad_dir/$label.err" || rc=$?
  expect_eq "cases.tsv $label" "2" "$rc"
done

# 20. Direct function checks (source pair.sh)
# shellcheck source=../pair.sh
source "$PAIR_SH"
WORK="$TMP/fnwork"; mkdir -p -- "$WORK"
PLACE="$TMP/fnplace"; mkdir -p -- "$PLACE/app"
! single_so_name && pass "single_so_name rejects 0" || fail "single_so_name rejects 0" "succeeded"
: >"$PLACE/app/a.so"; : >"$PLACE/app/b.so"
! single_so_name && pass "single_so_name rejects 2" || fail "single_so_name rejects 2" "succeeded"
rm -f -- "$PLACE/app/b.so"
expect_eq "single_so_name accepts 1" "a.so" "$(single_so_name)"
tok="$(make_token 'caller16@example.org')"
hdr_ok="$(printf '%s' "$tok" | cut -d. -f1 | tr '_-' '/+' | awk '{while(length($0)%4) $0=$0 "="; print}' | base64 -d)"
expect_eq "make_token header" '{"alg":"RS256","kid":"none"}' "$hdr_ok"
printf 'abc' >"$WORK/d1"; printf 'abcde' >"$WORK/d2"
expect_eq "diff_at prefix" "3" "$(diff_at "$WORK/d1" "$WORK/d2")"
expect_eq "bytes_repr at the end" "b'abc'" "$(bytes_repr "$WORK/d1" 3)"
: >"$WORK/d0"
expect_eq "bytes_repr empty" "b''" "$(bytes_repr "$WORK/d0" 0)"
head -c 5000000 /dev/zero | tr '\0' z >"$WORK/d5"
expect_eq "bytes_repr of a large file" "$((3 + 80))" "$(bytes_repr "$WORK/d5" 2000000 | wc -c)"
sed() { return 1; }
printf 'aaa' >"$WORK/s1"; printf 'bbb' >"$WORK/s2"
if agree 200 "$WORK/s1" 200 "$WORK/s2"; then fail "agree without sed" "says the same"; else pass "agree without sed"; fi
unset -f sed

# 21. A command that gives no answer at the end is a difference, and the other service is looked at too
for broken in showMainPID showResult journalctl stop; do
  fx="$TMP/broken-$broken"; make_fixture "$fx"
  if [[ "$broken" == journalctl ]]; then printf '#!/usr/bin/bash\nexit 1\n' >"$fx/bin/journalctl"; fi
  if [[ "$broken" == showMainPID ]]; then
    printf '#!/usr/bin/bash\n[[ "$5" == club-pair-clubd && -f "%s/logs/stopping" ]] && exit 1\nexec "%s/bin/systemctl.real" "$@"\n' "$fx" "$fx" >"$fx/systemctl"
    mv "$fx/bin/systemctl" "$fx/bin/systemctl.real"; mv "$fx/systemctl" "$fx/bin/systemctl"; chmod +x "$fx/bin/systemctl"
    : >"$fx/logs/stopping"
  else : >"$fx/fail_$broken"; fi
  rc="$(run_pair "$fx")"
  expect_eq "broken $broken exit" "1" "$rc"
  expect_has "broken $broken is said" "clubd " "$(cat "$fx/out")"
  expect_has "broken $broken summary" " differences," "$(cat "$fx/out")"
done

# 22. Names with spaces in state folder sorted under LC_ALL=C
fx="$TMP/spaces"; make_fixture "$fx"
mkdir -p -- "$fx/place"
cat >"$fx/bin/systemd-run" <<EOF
#!/usr/bin/bash
unit=""
for a in "\$@"; do [[ "\$a" == --unit=* ]] && unit="\${a#--unit=}"; done
if [[ "\$unit" == "club-pair-club_host" ]]; then
  d="\$(cat "$fx/digest")"
  printf 'application 1\nstate serving\nrunning %s\n' "\$d" >"$fx/var/club-pair-club_host/application"
  chmod 0600 "$fx/var/club-pair-club_host/application"
fi
: >"$fx/var/club-pair-clubd/has space"; : >"$fx/var/club-pair-club_host/has space"
: >"$fx/var/club-pair-clubd/.hidden"; : >"$fx/var/club-pair-club_host/.hidden"
EOF
chmod +x "$fx/bin/systemd-run"
rc="$(run_pair "$fx")"
expect_eq "state spaces+dotfile exit" "0" "$rc"

printf 'test_pair: %d passed, %d failed\n' "$PASSED" "$FAILED"
(( FAILED == 0 ))
