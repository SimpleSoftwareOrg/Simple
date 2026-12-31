#!/usr/bin/env bash
# farcopy with real folders and terminals, and a stand-in for restic that knows a key and locks what it keeps.
#   bash tools/farcopy/tests/farcopy_test.sh
# shellcheck disable=SC2016
set -uo pipefail
export LC_ALL=C
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
tool="$here/../farcopy"
# shellcheck source=tools/testtime/until.sh
. "$here/../../testtime/until.sh"
top="$(mktemp -d "${TMPDIR:-/tmp}/farcopy-test.XXXXXX")"
trap 'rm -rf -- "$top"' EXIT
paper=0123-4567-89AB-CDEF-GHJK-MNPQ-RSTV-WXYZ
passed=0 failed=0 rooms=0 said="" code=0

judge() { if [ "$1" = 0 ]; then passed=$((passed + 1)); else echo "FAIL: $2: $code: $said" >&2; failed=$((failed + 1)); fi; }
is() { [ "$2" = "$3" ]; judge $? "$1 is \"$3\", not \"$2\""; }
says() { [[ "$said" =~ $2 ]]; judge $? "$1 does not say $2"; }

program() { printf '#!/usr/bin/env bash\n%s\n' "$2" > "$room/$1" && chmod 755 "$room/$1"; }
settings() { # settings [LINE...]: the usual ones and these
  printf '%s\n' "# a comment" "copy $room/home" "store $room/store" "key $room/key" "state $room/state" "restic $room/restic" "check '$room/check' {folder}" "$@" > "$room/settings"
}
digest_of() { sha256sum < "$1" | cut -c 1-64; }
status() { # status [WORD [GOOD]]: the STATUS that eventcopy writes beside the events
  printf '%s good=%s events=%s new=1 blobs=%s digest=%s\n' "${1:-ok}" "${2:-2027-01-15T08:00:00Z}" "$(stat -c %s "$room/home/events.raw")" \
    "$(find "$room/home/blobs" -type f | wc -l)" "$(digest_of "$room/home/events.raw" | cut -c 1-16)" > "$room/home/STATUS"
}
put() { printf "$1" > "$room/home/events.raw" && status "${@:2}"; }
fresh() { # a new room with a copy of two events and one blob
  rooms=$((rooms + 1)) room="$top/$rooms"
  mkdir -p "$room/home/blobs"
  printf '%s\n' "${paper//-/}" > "$room/key"
  chmod 600 "$room/key"
  program restic 'store="$RESTIC_REPOSITORY" command="$3" pass=(-pass env:RESTIC_PASSWORD -aes-256-cbc -pbkdf2 -iter 1)
[[ "$1 $2" == "--cache-dir /"* ]] || exit 9
if [ -p "$store/slow" ]; then echo at work > "$store/slow"; read -r _ < "$store/never"; fi
if [ "$command" = init ]; then mkdir "$store" && openssl enc "${pass[@]}" -out "$store/key" <<< right; exit; fi
[ -d "$store" ] || exit 10
[ "$(openssl enc -d "${pass[@]}" -in "$store/key" 2> /dev/null)" = right ] || exit 12
if [ -e "$store/broken" ]; then printf "one\nthe line is cut\n\n"; exit 1; fi
if [ "$command" = backup ]; then flock -n "${0%/*}/home/lock" true || touch "${0%/*}/held"; tar -c "${!#}" | openssl enc "${pass[@]}" -out "$store/last"; exit; fi
openssl enc -d "${pass[@]}" -in "$store/last" | tar -x -C "${!#}" || exit 1
if [ -e "$store/damaged" ]; then echo "one file is damaged"; exit 1; fi'
  program check 'echo "records=2 digest=$(sha256sum < "$1/events.raw" | cut -c 1-64)"'
  program scan '! grep -q login "$1"'
  settings
  printf text > "$room/text"
  blob="$room/home/blobs/$(digest_of "$room/text")"
  cp "$room/text" "$blob"
  put 'one\ntwo\n'
}
run() { code=0; said="$("$tool" "$@" 2>&1 <<< "${typed:-$paper}")" || code=$?; }
begin() { run begin "$room/settings"; is "begin" 0 "$code"; says "begin" 'it is empty$'; }
send() { run send "$room/settings"; is "send" "${1:-0}" "$code"; is "STATUS after send" "$said" "$(cat "$room/state/STATUS")"; }
fetch() { run fetch "$room/settings" "$room/${1:-back}"; }

fresh # what was sent comes back with the key from the paper
printf 'size 7\n' > "$room/note"
settings "also $room/note" "scan $room/scan"
begin
send
says "a good run" '^ok good=2027-01-15T08:00:00Z at=[0-9TZ:-]+ events=8 digest=[0-9a-f]{16}$'
grep -q one "$room/store/last"
is "the store shows the events" 1 $?
is "the copy is free again before it is sent" yes "$([ -e "$room/held" ] && echo no || echo yes)"
rm "$room/key"
typed=" oi23 4567 89ab cdef ghjk mnpq rstv wxyz" fetch
says "the way back" '^ok folder=[^ ]*/back age=-?[0-9]+ digest=[0-9a-f]{16}$'
is "the way back" 0 "$code"
is "the events" $'one\ntwo' "$(cat "$room/back/events.raw")"
is "the blob" text "$(cat "$room/back/blobs/${blob##*/}")"
is "the settings" "size 7" "$(cat "$room/back/settings/0-note")"
is "the mode of what came back" 700 "$(stat -c %a "$room/back")"

fresh # one wrong letter does not open
begin
send
typed="${paper%Z}Y" fetch
is "a wrong letter" 2 "$code"
says "a wrong letter" 'the key does not open'
fetch
is "the folder is free after that" 0 "$code"

fresh # a copy that is not good stays here
begin
send
put 'one\n' FAIL
send 1
says "a copy that failed" '^FAIL good=2027-01-15T08:00:00Z .*it was never proven$'
put 'one\n'
mv "$room/home/STATUS" "$room/kept"
send 1
says "no STATUS" 'cannot be read'
mv "$room/kept" "$room/home/STATUS"
printf 'one\ntwo\nthree\n' > "$room/home/events.raw"
send 1
says "more events than STATUS says" 'another size'
put 'one\ntwo\n'
printf 'one\nTWO\n' > "$room/home/events.raw"
send 1
says "other events" 'another digest'
sed -i 's/digest=.*/digest=-/' "$room/home/STATUS"
send 1
says "no digest" 'never proven'

fresh # a lost or rotten blob stops all until it is healed
begin
send
printf 'rot!' > "$blob"
send 1
says "a rotten blob" '1 blobs are not what their names say'
rm "$blob"
cp "$room/text" "$blob"
send
rm "$blob"
send 1
says "a lost blob" '0 blobs, and its STATUS says 1'
cp "$room/text" "$blob"
send
fetch
is "after it was healed" 0 "$code"

fresh # a blob that the source dropped stays in the copy: more than its STATUS counts
printf old > "$room/old"
old="$room/home/blobs/$(digest_of "$room/old")"
cp "$room/old" "$old"
begin
send
fetch
is "the way back of both" 0 "$code"
is "two blobs came back" 2 "$(find "$room/back/blobs" -type f | wc -l)"

fresh # what a damaged store gives back is kept
begin
send
touch "$room/store/damaged"
fetch
is "a damaged store" 2 "$code"
says "a damaged store" 'one file is damaged'
is "what it gave" $'one\ntwo' "$(cat "$room/back/events.raw")"

fresh # folders named from where one stands
sed -i "s#^state .*#state state#" "$room/settings"
here="$PWD"
cd "$room" || exit 1
begin
send
run fetch settings back
is "a short way back" 0 "$code"
says "a short way back" "folder=$room/back "
cd "$here" || exit 1

fresh # a blob lost on the way back is seen
begin
send
program lost "\"$room/restic\" \"\$@\" && rm \"$room\"/back/blobs/*"
sed -i "s#^restic .*#restic $room/lost#" "$room/settings"
fetch
is "a blob lost on the way back" 1 "$code"
says "a blob lost on the way back" '^FAIL .*0 blobs, and its STATUS says 1$'

fresh # the log of all runs
begin
send
send
is "the log" 2 "$(grep -c '^ok ' "$room/state/log")"

fresh # a login in the settings stops all
printf 'login 7\n' > "$room/note"
begin
settings "also $room/note"
send 1
says "no scan" 'needs a line scan'
settings "also $room/note" "scan $room/scan"
send 1
says "a login" 'note holds what must not leave'
settings "also $room/note" "scan $room/nothing"
send 1
says "a scan that is not there" 'a scan does not run'
settings "also $room/nothing" "scan $room/scan"
send 1
says "a settings file that is not there" 'cannot be copied'
is "nothing left the house" no "$([ -e "$room/store/last" ] && echo yes || echo no)"

fresh # a cut line keeps the time of the last good one
begin
send
put 'one\ntwo\nthree\n' ok 2027-01-15T09:00:00Z
touch "$room/store/broken"
send 1
says "a cut line" '^FAIL good=2027-01-15T08:00:00Z .*restic backup ended with 1: the line is cut$'
rm "$room/store/broken"
send
says "the line is back" '^ok good=2027-01-15T09:00:00Z '
fetch
is "and the way back" 0 "$code"

fresh # without a store, a restic or a proof, or with an open key
send 1
says "no store" '^FAIL good=never .*no store yet'
begin
sed -i "s#^restic .*#restic $room/nothing#" "$room/settings"
send 1
says "no restic" 'restic does not start'
settings
sed -i "s#^check .*#check $room/nothing#" "$room/settings"
send 1
says "no proof" 'the proof does not run'
settings
chmod 644 "$room/key"
send 1
says "an open key" 'others may read'
run begin "$room/settings"
is "begin with an open key" 2 "$code"
rm "$room/key"
send 1
says "no key" 'there is no key'

fresh # what came back is looked at
begin
send
fetch
is "the first way back" 0 "$code"
fetch
is "a folder that is there" 2 "$code"
number=0
for answer in 'echo digest=0000' 'echo' 'echo "digest=$(sha256sum < "$1/events.raw")"; exit 1'; do
  number=$((number + 1))
  program check "$answer"
  fetch "other-$number"
  says "a proof that does \"$answer\"" '^FAIL .*the proof gives another digest$'
  is "a proof that does \"$answer\"" 1 "$code"
done

fresh # it waits for the copy, and a second run goes
printf 'size 7\n' > "$room/note"
mkfifo "$room/begun"
program scan "echo begun > '$room/begun'"
program check "[ -e '$room/free' ] || exit 1; $(sed 1d "$room/check")"
settings "also $room/note" "scan $room/scan"
begin
exec 7>> "$room/home/lock"
flock 7
"$tool" send "$room/settings" > "$room/first" 2>&1 7>&- < /dev/null &
first=$!
read -r _ < "$room/begun"
run send "$room/settings"
says "a second run" 'another run is at work'
is "a second run" 0 "$code"
number="$(stat -c %i "$room/home/lock")"
waits() { [ -e "$room/state/STATUS" ] || grep -q -- "-> .*:$number " /proc/locks; }
testtime_until waits
is "the first one waits" no "$([ -e "$room/state/STATUS" ] && echo yes || echo no)"
touch "$room/free"
exec 7>&-
wait "$first"
is "the first one ends" 0 $?
said="$(cat "$room/first")"
says "the first one" '^ok '

fresh # a stop reaches restic
begin
mkfifo "$room/store/slow" "$room/store/never"
"$tool" send "$room/settings" > "$room/first" 2>&1 < /dev/null &
first=$!
read -r _ < "$room/store/slow"
kill -TERM "$first"
wait "$first"
is "a stopped run" 1 $?
said="$(cat "$room/first")"
says "a stopped run" '^FAIL good=never .*restic backup ended with 143'

talk() { # talk WORD: runs `farcopy key` in a terminal and types there the shown key (right), a shorter one (short), or first a wrong one (second)
  local letter answer="" asked=0
  said="" shown=""
  mkfifo "$room/typing.$1" "$room/screen.$1"
  script -qec "'$tool' key '$room/new'" /dev/null < "$room/typing.$1" > "$room/screen.$1" &
  first=$!
  exec 6> "$room/typing.$1" 5< "$room/screen.$1"
  while IFS= read -r -N 1 letter <&5; do
    said+="$letter"
    if [ -z "$shown" ] && [[ "$said" == *"press Enter"* ]]; then
      [[ "$said" =~ ([0-9A-Z]{4}-){7}[0-9A-Z]{4} ]] && shown="${BASH_REMATCH[0]}"
      echo >&6
    elif [[ "$said" == *"Type it from the paper: " ]]; then
      asked=$((asked + 1)) answer="${shown,,}"
      case "$1:$asked" in short:* | second:1) answer="${shown#?}" ;; esac
      printf '%s\n' "$answer" >&6
    fi
  done
  exec 5<&- 6>&-
  code=0
  wait "$first" || code=$?
}

fresh # a key is shown once and typed again
talk right
is "a key" 0 "$code"
rest="${said^^}"
rest="${rest/"$shown"/}"
is "the key stands there once" no "$([[ "$rest" == *"$shown"* ]] && echo yes || echo no)"
says "a key" 'Right. The machine.s own copy is in'
says "the screen is cleared" $'\033\\[3J'
is "the kept key" "${shown//-/}" "$(cat "$room/new")"
is "its mode" 600 "$(stat -c %a "$room/new")"
before="$shown"
run key "$room/new"
is "a key that is there" 2 "$code"
rm "$room/new"
talk second
is "typed wrong once" 0 "$code"
says "typed wrong once" 'That is another key'
is "the next key is another one" yes "$([ -n "$shown" ] && [ "$shown" != "$before" ] && echo yes || echo no)"

fresh # a key typed wrong is not kept
talk short
is "three times wrong" 1 "$code"
says "three times wrong" 'Nothing was kept'
is "no key" no "$([ -e "$room/new" ] && echo yes || echo no)"
run key "$room/new"
is "no terminal" 2 "$code"
says "no terminal" 'only in a terminal'

fresh # wrong settings
for more in "copy again" "speed 7" also; do
  settings "$more"
  run send "$room/settings"
  is "the line $more" 2 "$code"
done
sed -i '/^also$/d; /^state/d' "$room/settings"
run send "$room/settings"
says "no state" 'no line state'
settings "restic '$room/restic"
sed -i '0,/^restic/{/^restic/d}' "$room/settings"
run begin "$room/settings"
says "an open quote" 'cannot be read'
run send
is "no settings" 2 "$code"
run send "$room/nothing"
is "settings that are not there" 2 "$code"
says "settings that are not there" 'nothing cannot be read$'

echo "farcopy_test: $passed passed, $failed failed"
[ "$failed" = 0 ]
