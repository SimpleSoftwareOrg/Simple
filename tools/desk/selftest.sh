#!/bin/bash
# Proves the image and the scripts on a local test page with a throw-away profile. Opens no real site. Cleans up after itself, also after a failure.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
. "$here/lib.sh"
work=$DESK_HOME/selftest.tmp
run=$work/run
failure=$DESK_HOME/selftest-failure
mkdir -p "$DESK_HOME"
desk_hours_set || desk_fail "$DESK_HOURS_MISSING"
desk_running && desk_fail "a guest is running; the self-test needs the desk for itself"
exec 8> "$DESK_HOME/selftest.lock"
flock -n 8 || desk_fail "another self-test is running"

site= stranger= holder= starting=
finish() {
  local code=$?
  trap - EXIT INT TERM
  if [ $code != 0 ] && [ -d "$run" ]; then
    desk_keep_evidence "$here" "$run" "$failure" "$work/site.log"
  fi
  for folder in "$run" "$work/other" "$work/let-go"; do "$here/stop.sh" --now --run "$folder" > /dev/null 2>&1 || true; done
  [ -z "$stranger" ] || pkill -P "$stranger" 2> /dev/null || true
  for helper in $site $stranger $holder $starting; do kill "$helper" 2> /dev/null || true; done
  [ $code = 0 ] || "$here/filter/filter.sh" log selftest > "$failure/filter.log" 2> /dev/null || true
  "$here/filter/filter.sh" stop selftest > /dev/null 2>&1 || true
  "$here/filter/world.sh" stop desk-world-selftest || true
  rm -rf "$work"
  exit $code
}
trap finish EXIT
trap 'exit 130' INT TERM
rm -rf "$work" "$failure"
umask 077
ulimit -Sc "$(ulimit -Hc)"  # start.sh must forbid core dumps itself
mkdir -p "$work" "$failure"

passed() { echo "  ok  $*" | tee -a "$work/checks"; }
wrong() { echo "  FAILED  $*"; exit 1; }
# In a subshell, so that a setting made for one check does not reach the guests that are started later.
yes_for() { local name=$1; shift; ("$@") > /dev/null || wrong "$name"; passed "$name"; }
no_for() { local name=$1; shift; ("$@") > /dev/null && wrong "$name"; passed "$name"; }

callers_hours=$DESK_NO_START_HOURS
judged=$(desk_judged "$here")
echo "== judged: $judged"
echo "== rules of the scripts"
hosts() { printf "$1" > "$work/try"; desk_hosts_ok "$work/try"; }
page() { desk_page_ok "$1" "$work/try"; }
yes_for "start allowed beside the listed hours" eval 'DESK_NO_START_HOURS="12 13"; desk_hour_ok 11 && desk_hour_ok 14'
no_for "no start in the first listed hour" eval 'DESK_NO_START_HOURS="12 13"; desk_hour_ok 12'
no_for "no start in the second listed hour" eval 'DESK_NO_START_HOURS="12 13"; desk_hour_ok 13'
yes_for "none: a start at any time" eval 'DESK_NO_START_HOURS=none; desk_hour_ok 12'
(for hours in "" "3 4" "12,13" "24" "none 12" "12  13"; do DESK_NO_START_HOURS=$hours; if desk_hours_set || desk_hour_ok 11; then exit 1; fi; done) ||
  wrong "a missing or unclear list of hours is taken"
passed "a missing or unclear list of hours is not taken"
no_for "no start without free space" desk_space_ok "$DESK_HOME" 1000000
no_for "hosts: a capital letter is refused" hosts 'Form.test.example\n'
no_for "hosts: a wildcard needs two labels" hosts '*.example\n'
no_for "hosts: an empty file is refused" hosts ''
no_for "hosts: an empty line is refused" hosts 'form.test.example\n\n'
label=$(printf 'a%.0s' {1..57})
name=$label.$label.test.example
no_bad_line() { printf "$1" > "$work/try"; desk_hosts_problem "$work/try"; }
yes_for "hosts: names of 128 characters" hosts "$name\\n*.$name\\n"
message=$(no_bad_line "form.test.example\\n*.b$name\\n") && wrong "a name of 129 characters is accepted"
[ "$message" = "line 2 of the hosts file has a name over 128 characters: $work/try" ] || wrong "unclear message: $message"
passed "$message"
no_for "hosts: a part of 64 characters is refused" hosts "aaaaaaa$label.test.example\\n"
no_for "hosts: a letter outside a to z is refused" hosts '\303\244.test.example\n'
no_for "hosts: an address is refused" hosts '10.0.0.1\n'
no_for "hosts: 257 lines are refused" hosts "$(printf 'form.test.example\\n%.0s' {1..257})"
message=$(no_bad_line 'form.test.example\n\n') && wrong "an empty line is accepted"
[ "$message" = "line 2 of the hosts file is not a lowercase host name: $work/try" ] || wrong "unclear message: $message"
passed "$message"
yes_for "hosts: names and wildcards" hosts 'www.site.invalid\n*.pictures.invalid\nform.test.example\n'
yes_for "page: https on a listed host" page 'https://www.site.invalid/new?a=1'
yes_for "page: below a wildcard" page 'https://a.b.pictures.invalid/'
no_for "page: the wildcard's own name" page 'https://pictures.invalid/'
no_for "page: http on a real host" page 'http://www.site.invalid/'
no_for "page: a user part" page 'https://www.site.invalid@other.invalid/'
no_for "page: a quote" page 'https://www.site.invalid/"onclick='
no_for "page: another host" page 'https://other.invalid/'
warnings() { printf "$1" > "$work/try"; desk_write_policy "$work/try" "$here/guest/policy.json" "$work/policy"; grep -o '"SSLErrorOverride.*' "$work/policy" | tr -d '\n'; }
none='"SSLErrorOverrideAllowed": false,"SSLErrorOverrideAllowedForOrigins": '
[ "$(warnings 'www.site.invalid\n*.test.example\nform.test.example.site.invalid\n')" = "$none[]," ] || wrong "a warning about a certificate can be passed on a real host"
passed "certificate: on a real host nobody may pass Chrome's warning"
[ "$(warnings 'www.site.invalid\nform.test.example\n')" = "$none[\"https://form.test.example\"]," ] || wrong "the stand-in's certificate cannot be passed"
passed "certificate: only a name below test.example may, for the stand-in"

message=$(env -u DESK_HOME "$here/stop.sh" 2>&1) && wrong "a script ran without DESK_HOME"
[[ $message == "desk: set DESK_HOME "* && $message != *$'\n'* ]] || wrong "unclear message: $message"
passed "without DESK_HOME nothing runs"
if grep -rnE '/data/|/home/[a-z]+' "$here" --exclude-dir=guest --exclude=selftest.sh; then wrong "a path of one machine is in the files"; fi
passed "no path of one machine in the files"
[ "$(bash -c '. "$1/lib.sh"; ulimit -Sc' _ "$here")" = 0 ] || wrong "a program that gets the key can leave a core dump"
passed "no core dump of the programs that get the key"
desk_checks "$work/checks" "$here/test/rules.py"
desk_checks "$work/checks" "$here/test/profile.sh"

[ "$DESK_NO_START_HOURS" = "$callers_hours" ] || wrong "the checks changed the caller's hours"
passed "the caller's hours still hold for the guests below"

echo "== packages"
genuine=$(awk '$2 == "seatd" {print $6}' "$here/versions.txt")
mkdir -p "$work/home/debs"
ln "$DESK_HOME"/debs/*.deb "$work/home/debs/"
bad=$work/home/debs/$genuine.deb
cp --remove-destination "$DESK_HOME/debs/$genuine.deb" "$bad"
printf X | dd of="$bad" bs=1 seek=9000 conv=notrunc status=none
[ "$(stat -c %s "$bad")" = "$(stat -c %s "$DESK_HOME/debs/$genuine.deb")" ] || wrong "the changed package has another size"
cmp -s "$bad" "$DESK_HOME/debs/$genuine.deb" && wrong "the package was not changed"
no_for "a changed package of the same size is not taken from its address" desk_fetch "file://$bad" "$genuine" "$work/fetched.deb"
[ -z "$(ls "$work"/fetched.deb* 2> /dev/null)" ] || wrong "the changed package was kept"
yes_for "the genuine package is taken" desk_fetch "file://$DESK_HOME/debs/$genuine.deb" "$genuine" "$work/fetched.deb"
printf 'pool/main/s/seatd/seatd_1+2.deb %s\n' "$genuine" > "$work/signed"
signed() { desk_sum_ok "$1" "$(desk_signed_sum "$work/signed" "$2")"; }
yes_for "signed list: the genuine package" signed "$work/fetched.deb" https://deb.debian.org/debian/pool/main/s/seatd/seatd_1%2b2.deb
no_for "signed list: a changed package is refused" signed "$bad" https://deb.debian.org/debian/pool/main/s/seatd/seatd_1%2b2.deb
no_for "signed list: a package that is not in it is refused" signed "$work/fetched.deb" https://deb.debian.org/debian/pool/other.deb
message=$(DESK_HOME=$work/home DESK_IMAGE=$work/home/image "$here/build.sh" 2>&1) && wrong "a build took a changed package"
[[ $message == *"a package does not match versions.txt"* && $message != *"== install"* ]] || wrong "unclear message: $message"
passed "a changed package of the same size in the cache stops the build before anything is unpacked"
rm -rf "$work/home"

echo "== what is not ours"
other=$work/other
mkdir "$other"
bash -c 'sleep 300; true' -pidfile "$other/qemu.pid" > /dev/null 2>&1 8>&- &
stranger=$!
echo $stranger > "$other/qemu.pid"
touch "$other/theirs.sock"
"$here/stop.sh" --run "$other" > /dev/null || true
kill -0 $stranger 2> /dev/null && [ -e "$other/theirs.sock" ] && [ -e "$other/qemu.pid" ] || wrong "stop.sh touched a folder that start.sh did not make"
passed "stop.sh leaves another folder alone"
touch "$other/$DESK_MARK"
(exec 9> "$DESK_LOCK"; flock 9; exec sleep 300) > /dev/null 2>&1 8>&- &
holder=$!
for _ in {1..50}; do desk_running && break; sleep 0.1; done
message=$("$here/stop.sh" --run "$other" 2>&1) && wrong "stop.sh reports success while a guest holds the desk"
[[ $message == *"nothing was stopped"* ]] || wrong "unclear message: $message"
passed "stop.sh reports an error when the desk is held and nothing was stopped"
kill -0 $stranger 2> /dev/null && [ -e "$other/theirs.sock" ] || wrong "stop.sh ended a program that is not the guest, or deleted a file that is not ours"
passed "stop.sh ends no other program and deletes no other file"
pkill -P $stranger 2> /dev/null || true
kill $holder $stranger 2> /dev/null || true
holder= stranger=
rm "$other/theirs.sock"
touch "$other/read.sock"
(exec 9> "$DESK_LOCK"; flock 9; exec sleep 300) > /dev/null 2>&1 8>&- &
holder=$!
for _ in {1..50}; do desk_running && break; sleep 0.1; done
desk_tidy "$other"
[ -e "$other/read.sock" ] || wrong "the sockets of another start were deleted"
kill $holder
holder=
for _ in {1..50}; do desk_running || break; sleep 0.1; done
desk_tidy "$other"
[ ! -e "$other/read.sock" ] || wrong "the sockets of an ended guest stay"
passed "sockets are deleted only while no guest has the desk"
for _ in {1..50}; do desk_running || break; sleep 0.1; done

echo "== a wrong key"
printf 'form.test.example\n' > "$work/hosts"
"$here/profile.sh" new "$work/key" "$work/profile.qcow2" > /dev/null
head -c 32 /dev/urandom | base64 -w0 > "$work/wrong-key"
printf 'Test-%s' "$(head -c 12 /dev/urandom | od -An -tx1 | tr -d ' \n')" > "$work/password"
mkdir "$work/site"
"$here/test/site.py" "$work/site/sock" "$work/site.log" > "$work/site-errors.log" 2>&1 8>&- &
site=$!
options=(--page https://form.test.example/ --filter "$DESK_HOME/filter/selftest" --profile "$work/profile.qcow2")
message=$("$here/start.sh" --key "$work/key" --run "$run" "${options[@]}" 2>&1 8>&-) && wrong "a guest started without a filter"
[[ $message == *"no filter answers in "* ]] || wrong "unclear message: $message"
passed "without a filter no guest starts"
"$here/filter/world.sh" start desk-world-selftest desk-filter:current "$work/world" "$work/site/sock"
DESK_FILTER_NETWORK=container:desk-world-selftest "$here/filter/filter.sh" start selftest "$work/hosts" | sed 's/^/  /'
start() { "$here/start.sh" --key "${1:-$work/key}" --run "${2:-$run}" "${options[@]}" 8>&-; }
message=$(unset DESK_NO_START_HOURS; start 2>&1) && wrong "a guest started without DESK_NO_START_HOURS"
[ "$message" = "desk: $DESK_HOURS_MISSING" ] || wrong "unclear message: $message"
passed "without DESK_NO_START_HOURS no guest starts"
message=$(start "$work/wrong-key" 2>&1) && wrong "a wrong key started the guest"
[[ $message == *"the key does not open the profile disk; nothing was started"* ]] || wrong "unclear message: $message"
desk_running && wrong "a guest runs after a wrong key"
passed "$message"
cp "$work/key" "$work/open-key"
chmod 644 "$work/open-key"
no_for "a key file that others can read is refused" eval 'start "$work/open-key" 2> /dev/null'
grep -qaF "$(cat "$work/password")" "$work/profile.qcow2" && wrong "the profile disk is not encrypted"
[ "$(qemu-img info "$work/profile.qcow2" | grep -c 'format: luks')" = 1 ] || wrong "the profile disk is not LUKS"
passed "the profile disk is LUKS"

touch "$other/theirs.sock"
rm "$other/$DESK_MARK"
message=$(start "$work/key" "$other" 2>&1) && wrong "start.sh took a folder with other files"
[[ $message == *"holds other files"* ]] || wrong "unclear message: $message"
passed "start.sh refuses a folder with other files"

echo "== a guest that gives the lock back and runs on"
let_go=$work/let-go
mkdir "$let_go"
touch "$let_go/$DESK_MARK" "$let_go/profile" "$let_go/read.sock"
scope=desk-$$-$RANDOM.scope
echo "$scope $let_go" > "$DESK_GUEST"
(exec 9> "$DESK_LOCK"; flock 9; exec systemd-run --user --scope --unit "$scope" --quiet --collect bash -c 'trap "" TERM; flock -u 9; echo ready > "$1"; exec sleep 300' _ "$let_go/ready") > /dev/null 2>&1 8>&- &
for _ in {1..100}; do [ -s "$let_go/ready" ] && break; sleep 0.1; done
[ -s "$let_go/ready" ] && flock -n "$DESK_LOCK" true || wrong "the stand-in did not give the lock back; this test proves nothing"
state() { systemctl --user show -p ActiveState --value "$scope"; }
[ "$(state)" = active ] || wrong "the stand-in does not run; this test proves nothing"
message=$(start "$work/key" "$let_go" 2>&1) && wrong "a second guest started beside it"
[[ $message == *"gave the desk's lock back and still runs"* ]] || wrong "unclear message: $message"
message=$("$here/profile.sh" keep "$let_go/profile" 2>&1) && wrong "its profile was copied"
[[ $message == *"a guest is running"* ]] || wrong "unclear message: $message"
desk_tidy "$let_go"
[ -e "$let_go/read.sock" ] || wrong "its sockets were deleted"
passed "no start, no copy of the profile, no tidying beside it"
message=$("$here/stop.sh" --now --run "$let_go" 2>&1) || wrong "stop.sh did not end it: $message"
[ "$(state)" = inactive ] || wrong "stop.sh says \"$message\" and it runs on"
[[ $message == *"was ended; a person may have to sign in again" ]] || wrong "unclear message: $message"
passed "stop.sh ends it" "$message"

echo "== a start that is broken off"
"$here/start.sh" --key "$work/key" --run "$run" "${options[@]}" 8>&- > /dev/null 2>&1 &
starting=$!
for _ in {1..1200}; do [ -s "$run/qemu.pid" ] || ! kill -0 $starting 2> /dev/null && break; sleep 0.05; done # on a busy host the image's hash alone takes seconds
[ -s "$run/qemu.pid" ] || wrong "the start did not get as far as the guest"
kill $starting
wait $starting && wrong "a start that was broken off reports success"
starting=
desk_running && wrong "the guest runs on after its start was broken off"
[ -z "$(ls "$run"/*.sock "$run/qemu.pid" 2> /dev/null)" ] || wrong "sockets are left"
passed "the guest ends with it, nothing is left"
# QEMU as somebody else's child: the start cannot learn its number, as when it comes too late.
mkdir "$work/late"
printf '#!/bin/bash\n%s "$@" &\nwait\n' "$(command -v bwrap)" > "$work/late/bwrap"
chmod +x "$work/late/bwrap"
PATH="$work/late:$PATH" "$here/start.sh" --key "$work/key" --run "$run" "${options[@]}" 8>&- > "$work/late/said" 2>&1 & # not start(): kill would only end the shell around it
starting=$!
for _ in {1..1800}; do grep -aqs '^desk: ready' "$run/console.log" || ! kill -0 $starting 2> /dev/null && break; sleep 0.1; done
scope=$(desk_scope) && scope=${scope%% *} && desk_scope_runs "$scope" || wrong "the guest without a number did not run: $(tail -n 2 "$work/late/said")"
sleep 2
kill -0 $starting 2> /dev/null && [ ! -s "$work/late/said" ] || wrong "a start reports ready without the guest's number"
[ ! -s "$run/qemu.pid" ] || wrong "the start knows the number after all; this test proves nothing"
kill $starting
sleep 0.05
kill $starting 2> /dev/null || true # a second signal must not end the cleaning half-way
wait $starting && wrong "a start that was broken off reports success"
starting=
for _ in {1..50}; do desk_running || break; sleep 0.1; done
desk_running && wrong "the guest whose number nobody knew runs on"
desk_scope_runs "$scope" && wrong "something of the guest is left in $scope"
[ -z "$(ls -d "$run"/*.sock "$run/qemu" 2> /dev/null)" ] || wrong "the cleaning was ended half-way"
passed "a guest whose number nobody knows is never reported ready, and ends too"

echo "== first start"
seconds() { local now; now=$(date +%s%N); echo "$(((now - $1) / 100000000))" | sed 's/.$/.&/; s/^\./0./'; }
# What a guest that was taken over could leave: links to files of the user in the places that the next start writes to.
echo untouched > "$work/secret"
chmod 640 "$work/secret"
mkdir "$work/theirs"
rm -rf "$run/config"
ln -s "$work/theirs" "$run/config"
mkdir -p "$run/shots"
ln -sfn "$work/secret" "$run/shots/screen.png"
shots=$(stat -c %i "$run/shots")
for name in hosts console.log qemu.log qemu.pid; do ln -sfn "$work/secret" "$run/$name"; done
for name in policy.json start.new start.html; do ln -s "$work/secret" "$work/theirs/$name"; done
began=$(date +%s%N)
start 47< "$work/theirs" | sed 's/^/  /'
first_start=$(seconds "$began")
guest=$(cat "$run/qemu.pid")
[ "$(cat "$work/secret")" = untouched ] && [ "$(stat -c %a "$work/secret")" = 640 ] || wrong "the start wrote through a link that an earlier guest left"
[ ! -L "$run/config" ] && [ ! -L "$run/hosts" ] && [ ! -L "$run/console.log" ] || wrong "a link of an earlier guest is still there"
passed "links that an earlier guest left are not followed"
[ -z "$(ls -A "$run/shots")" ] && [ "$(stat -c %i "$run/shots")" = "$shots" ] || wrong "shots is not the same folder, emptied"
passed "shots is emptied and stays the same folder: who has it open sees the next pictures"
[ "$(stat -c %a "$run")" = 700 ] || wrong "the folder is open to others"
[ "$(stat -L -c %a "$run"/*.sock | sort -u)" = 600 ] || wrong "a socket is open to others"
passed "folder 0700, sockets 0600"
message=$(start 2>&1) && wrong "a second guest started"
[[ $message == *"a guest is running already"* ]] || wrong "unclear message: $message"
passed "a second start is refused"
root=/proc/$guest/root
[ -d "$root$run/config" ] || wrong "nobody can say what QEMU sees"
[ ! -e "$root$here/selftest.sh" ] && [ ! -e "$root/run" ] && [ ! -e "$root/etc" ] && [ ! -e "$root/var" ] || wrong "QEMU sees more files than it needs"
for space in pid net ipc mnt user; do [ "$(readlink "/proc/$guest/ns/$space")" != "$(readlink /proc/$$/ns/$space)" ] || wrong "QEMU shares the host's space: $space"; done
[ "$(awk 'NR > 2 {print $1}' "/proc/$guest/net/dev")" = lo: ] || wrong "QEMU has a network"
passed "QEMU sees its own files only, no network and no other process"
[ "$(cd "$root$run" && ls -A | LC_ALL=C sort | tr '\n' ' ')" = "config console.log media qemu.pid qmp.sock read.sock shots stop.sock vnc.sock " ] || wrong "QEMU sees more of the run folder than it needs: $(ls -A "$root$run" | tr '\n' ' ')"
awk -v run="$run" '$5 == run "/config" || $5 == run "/media" {found++; if ($6 !~ /^ro(,|$)/) bad = 1} END {exit bad || found != 2}' "/proc/$guest/mountinfo" || wrong "QEMU can write to config or media"
passed "of the run folder QEMU may write its sockets, console.log and shots, nothing that the scripts write"
for handle in /proc/"$guest"/fd/*; do [ "$(readlink "$handle")" != "$work/theirs" ] || wrong "a folder that the caller had open went through the wall"; done
passed "a folder that the caller of start.sh has open does not reach QEMU"
desk_guest_ours "$guest" "$run" || wrong "the guest is not known as the one that was started"
echo "desk-1-1.scope $(readlink -f "$run")" > "$work/another.scope"
(DESK_GUEST=$work/another.scope; desk_guest_ours "$guest" "$run") && wrong "a QEMU outside the noted scope was taken for the guest"
desk_guest_ours $$ "$run" && wrong "this script was taken for the guest"
passed "the guest is known by its program, folder, scope and lock, not by one of them"
if grep -qaF -f "$work/key" /proc/[0-9]*/cmdline 2> /dev/null; then wrong "a process shows the key"; fi
passed "no process shows the key"
group=/sys/fs/cgroup$(cut -d: -f3- "/proc/$guest/cgroup")
[ "$(cat "$group/memory.swap.max")" = 0 ] || wrong "the guest's memory can go to the swap file"
[ "$(awk '/^Max core file size/ {print $5 $6}' "/proc/$guest/limits")" = 00 ] || wrong "a core dump is possible"
tr '\0' '\n' < "/proc/$guest/cmdline" | grep -q 'dump-guest-core=off' || wrong "a dump would hold the guest's memory"
passed "the guest's memory: no swap, no core dump"
[ "$(awk '/^Max file size/ {print $4}' "/proc/$guest/limits")" = 4294967296 ] || wrong "console.log can fill the disk"
passed "no file of the guest grows over 4 GB"
desk_checks "$work/checks" "$here/test/run.py" first "$work"

# Everything QEMU has open for writing on a disk: only the encrypted profile and the logs.
for handle in /proc/"$guest"/fd/*; do
  file=$(readlink "$handle") || continue
  case $file in /memfd:* | /dev/* | "$work/profile.qcow2" | "$run/console.log" | "$run/qemu.log" | "$run/qemu.pid" | "$DESK_LOCK") continue ;; /*) ;; *) continue ;; esac
  (($(awk '$1 == "flags:" {print $2}' "/proc/$guest/fdinfo/${handle##*/}") & 3)) && wrong "the guest can write to $file"
done
[ "$(awk '$1 == "VmSwap:" {print $2}' "/proc/$guest/status")" = 0 ] || wrong "the guest's memory is in the swap file"
passed "outside the encrypted profile the guest writes only its logs"
memory=$(awk '$1 == "VmHWM:" {printf "%.1f", $2 / 1e6}' "/proc/$guest/status")

echo "== stop, and a second start with the same profile"
began=$(date +%s%N)
message=$("$here/stop.sh" --run "$run")
stop_time=$(seconds "$began")
desk_running && wrong "the guest still runs"
[[ $message == *"the guest's network is cut; waiting $DESK_SIGN_IN_SECONDS s"*"desk: stopped" ]] || wrong "unclear message: $message"
[ "${stop_time%.*}" -ge "$DESK_SIGN_IN_SECONDS" ] || wrong "stop.sh waited $stop_time s only"
passed "stop.sh cuts the network and waits until the last sign-in is on the disk"
grep -aq '^desk: profile closed' "$run/console.log" || wrong "Chrome or the profile was not closed in order"
passed "Chrome and the profile were closed in order"
mkdir "$work/logs"
cp "$run"/*.log "$work/logs/"
began=$(date +%s%N)
start | sed 's/^/  /'
second_start=$(seconds "$began")
"$here/stop.sh" --run "$run" > "$work/broken-off" 2>&1 8>&- &
stopping=$!
for _ in $(seq $((DESK_QUIET_MOST * 10 + 100))); do grep -q waiting "$work/broken-off" && break; sleep 0.1; done
kill $stopping
wait $stopping && wrong "a stop that was broken off reports success"
desk_running && grep -q "broken off; the guest runs on" "$work/broken-off" || wrong "unclear: $(cat "$work/broken-off")"
desk_checks "$work/checks" "$here/test/run.py" again "$work"
passed "a stop that is broken off gives the guest its network back"
kill -9 "$(cat "$run/qemu.pid")"
sleep 1
"$here/stop.sh" --run "$run" | sed 's/^/  /'
start | sed 's/^/  /'
desk_checks "$work/checks" "$here/test/run.py" again "$work" | sed 's/second start/start after a crash/'
began=$(date +%s%N)
message=$("$here/stop.sh" --now --run "$run")
[ "$(seconds "$began" | cut -d. -f1)" -lt "$DESK_SIGN_IN_SECONDS" ] || wrong "stop.sh --now waited"
[[ $message == "desk: stopped at once; a sign-in may be lost"* ]] || wrong "unclear message: $message"
passed "stop.sh --now does not wait and says what that can cost"

echo "== the profile from before a run goes back"
"$here/profile.sh" keep "$work/profile.qcow2" | sed 's/^/  /'
start | sed 's/^/  /'
"$here/profile.sh" back "$work/profile.qcow2" > /dev/null 2>&1 && wrong "the profile was changed under a running guest"
"$here/stop.sh" --run "$run" > /dev/null
used=$(sha256sum < "$work/profile.qcow2")
message=$(start 2>&1) && wrong "a guest started although nobody said how the last run ended"
[[ $message == *"is not finished"* ]] || wrong "unclear message: $message"
"$here/profile.sh" back "$work/profile.qcow2" | sed 's/^/  /'
[ "$(sha256sum < "$work/profile.qcow2")" != "$used" ] || wrong "the used profile is still there"
message=$(start 2>&1) && wrong "a guest started although nobody has seen that the profile went back"
[[ $message == *"went back to that of"*"profile.sh seen"* ]] || wrong "unclear message: $message"
"$here/profile.sh" seen "$work/profile.qcow2" | sed 's/^/  /'
passed "after going back no guest starts until a person has seen it"
start | sed 's/^/  /'
desk_checks "$work/checks" "$here/test/run.py" again "$work" | sed 's/second start/start with the profile from before the run/'
"$here/stop.sh" --run "$run" > /dev/null

echo "== logs"
for secret in key password; do
  if grep -rqaF -f "$work/$secret" "$work/logs" "$run" "$work"/site*.log; then wrong "a log holds the $secret"; fi
done
passed "no log holds the key or the text of the password field"
[ "$(desk_judged "$here")" = "$judged" ] || wrong "the image or the scripts changed during the run"
count=$(grep -c '^  ok ' "$work/checks")
disk=$(du -sm "$work" | cut -f1)
rm -rf "$failure"
echo "== PASSED to the end: $count checks; $judged; start $first_start s, second start $second_start s, stop $stop_time s, peak memory $memory GB," \
  "disk: image $(du -sm "$DESK_IMAGE" | cut -f1) MB, profile and logs $disk MB; free now $(desk_free_gb "$DESK_HOME") GB"
