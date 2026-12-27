#!/usr/bin/env bash
set -euo pipefail
[ "$#" -ge 1 ] && [ -x "$1" ] || {
  echo "usage: rescue_trial.sh STARTER [PART...]" >&2
  exit 2
}
here="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")" && pwd)"
rescue="$here/../factory-rescue"
work="$(mktemp -d "${TMPDIR:-/tmp}/rescue-trial.XXXXXX")"
home="$work/home"
declare -A version=()

fail() {
  echo "rescue_trial: $*" >&2
  cat "$work/said" "$home/rescue.log" >&2 || true
  exit 1
}

stop_all() {
  local process left=120
  process="$(cat "$work/starter.pid" 2> /dev/null || true)"
  [ -n "$process" ] || return 0
  kill -TERM "$process" 2> /dev/null || true
  while kill -0 "$process" 2> /dev/null && [ "$left" -gt 0 ]; do
    left=$((left - 1))
    sleep 0.05
  done
  kill -KILL "$process" 2> /dev/null || true
  rm "$work/starter.pid"
}
trap 'stop_all; rm -rf -- "$work"' EXIT

make_version() {
  local name="$1" look="$2" digest
  cat > "$work/start" << SCRIPT
#!/usr/bin/env bash
[ "\${1:-}" != look ] || [ $name != slow ] || exec sleep 30
[ "\${1:-}" != look ] || { [ $look = 0 ] || echo "part launch is damaged" >&2; exit $look; }
echo $name >> "\$WORK/starts"
trap "exit 0" TERM
[ ! -e "\$WORK/fails-$name" ] || exit 4
[ $name = mute ] || echo ready >&3
while :; do sleep 1 & wait \$!; done
SCRIPT
  digest="$(sha256sum "$work/start" | cut -d ' ' -f 1)"
  install -m 700 "$work/start" "$home/app/$digest"
  version["$name"]="$digest"
}

set_up() {
  export WORK="$work" RESCUE_WAIT_S=6 RESCUE_SOON_S=2 RESCUE_LOOK_S=2 RESCUE_END_S=10 PATH="$work/bin:$PATH"
  mkdir -p "$home/app" "$work/bin"
  cp "$1" "$home/starter"
  printf '#!/bin/sh\necho "$*" >> "$WORK/units"\n[ -e "$WORK/unit-works" ] || exit 1\n[ ! -e "$WORK/unit-lies" ] || exit 0\n[ "$2" != reset-failed ] || exit 1\n[ "$2" != start ] || setsid -f "$WORK/home/begin" < /dev/null > /dev/null 2>&1\n' > "$work/bin/systemctl"
  cat > "$home/begin" << 'SCRIPT'
#!/usr/bin/env bash
echo "$$" > "$WORK/starter.pid"
exec "$WORK/home/starter" "$WORK/home" run --ready-ms 60000 --trial-ms 300 --end-ms 500 --pause-ms 50
SCRIPT
  chmod 755 "$home/begin" "$work/bin/systemctl"
  make_version one 0
  make_version two 0
  make_version mute 0
  make_version torn 1
  make_version slow 0
  "$home/starter" "$home" take "${version[one]}" > /dev/null
  "$home/starter" "$home" take "${version[two]}" > /dev/null
}

ask() {
  local want="$1" code=0
  shift
  "$rescue" "$home" "$@" > "$work/said" 2>&1 || code=$?
  [ "$code" = "$want" ] || fail "$* ends with $code, not $want"
}

runs() {
  [ "$(tail -n 1 "$work/starts")" = "$1" ] && grep -qE '^run [0-9]+ ready ' "$home/run" || fail "$1 does not run"
  "$home/starter" "$home" status | grep -qx "frozen yes" || fail "releases may come in after a rescue"
  echo "rescue_trial: $2 ok"
}

comes_back() {
  local left=100
  until [ "$(tail -n 1 "$work/starts")" = "$1" ] && grep -qE '^run [0-9]+ ready ' "$home/run"; do
    [ "$left" != 0 ] || fail "$1 does not come back"
    left=$((left - 1))
    sleep 0.05
  done
  runs "$@"
}

app() { sed -n 's/^run [0-9]* [a-z]* \([0-9]*\) .*/\1/p' "$home/run"; }
count() { wc -l < "$work/starts"; }

kill_both() {
  local process
  process="$(app)"
  kill -KILL "$(cat "$work/starter.pid")" "$process"
  rm "$work/starter.pid"
  while kill -0 "$process" 2> /dev/null; do sleep 0.05; done
}

with_pinned() {
  ask 0 pin "${version[one]}"
  ask 0 start pinned
}

part_plain() {
  ask 0 pin "${version[one]:0:8}"
  [ ! -e "$work/starts" ] || fail "pin starts something"
  ask 0 start pinned
  runs one "nothing runs, the pinned version is started without a service"
  ask 0 start "${version[two]:0:12}"
  runs two "another kept version while the starter runs"
  stop_all
  echo factory.service > "$home/unit"
  touch "$work/unit-works"
  ask 0 start before
  runs one "the version before, through the service"
  grep -qx -- "--user start factory.service" "$work/units" || fail "the service was not used"
}

part_refused() {
  with_pinned
  ask 0 show
  grep -qx "kept ${version[one]} current pinned" "$work/said" || fail "show does not name the pinned version"
  grep -qx "kept ${version[torn]} CANNOT-START: part launch is damaged" "$work/said" || fail "show does not name the damaged version"
  ask 2 start "${version[torn]}"
  grep -q "part launch is damaged" "$work/said" || fail "the reason is missing"
  ask 2 pin "${version[torn]}"
  ask 2 start 00000000
  ask 2 start "../${version[one]}"
  runs one "what cannot start changes nothing"
}

part_mute() {
  with_pinned
  "$home/starter" "$home" thaw > /dev/null
  RESCUE_WAIT_S=2 ask 2 start "${version[mute]}" &
  until grep -qx "trial ${version[mute]}" "$home/run"; do sleep 0.05; done
  await_frozen
  wait "$!"
  grep -q "did not say ready" "$work/said" || fail "a version that never answers is called good"
  ask 0 start pinned
  runs one "back from a version that never answers"
}

await_frozen() {
  local left=20
  until "$home/starter" "$home" status | grep -qx "frozen yes"; do
    left=$((left - 1))
    [ "$left" -gt 0 ] || fail "releases may come in while the version is on trial"
    sleep 0.05
  done
  ! grep -q "did not say ready" "$work/said" || fail "the way was closed only after the end"
}

part_killed() {
  with_pinned
  lines="$(count)"
  kill_both
  ask 0 start pinned
  [ "$(count)" -gt "$lines" ] || fail "an old file run is taken for a start"
  runs one "both were killed, the old file run still says ready"
}

part_nothing_starts() {
  with_pinned
  kill_both
  mv "$home/begin" "$home/begin.away"
  ask 2 start pinned
  mv "$home/begin.away" "$home/begin"
  ask 0 start pinned
  runs one "nothing that could start it is no success"
}

part_hung() {
  with_pinned
  kill -STOP "$(app)"
  lines="$(count)"
  ask 0 start pinned
  [ "$(count)" -gt "$lines" ] || fail "a hung factory was left hanging"
  runs one "a hung factory of the same version is started again"
}

part_service_lies() {
  with_pinned
  touch "$work/unit-works" "$work/unit-lies"
  echo factory.service > "$home/unit"
  stop_all
  ask 0 start pinned
  runs one "a service that says yes and starts nothing"
  rm "$work/unit-lies"
}

part_held() {
  with_pinned
  "$home/starter" "$home" thaw > /dev/null
  touch "$work/fails-two"
  "$home/starter" "$home" take "${version[two]}" > /dev/null
  until [ "$(tr "\n" " " < "$work/starts")" = "one two one " ] && grep -qx "proven ${version[one]}" "$home/run"; do sleep 0.05; done
  rm "$work/fails-two"
  ask 0 start "${version[two]}"
  runs two "a version that is held after a going back"
}

part_given_up() {
  local current
  with_pinned
  "$home/starter" "$home" thaw > /dev/null
  touch "$work/fails-one" "$work/fails-two"
  kill -KILL "$(app)"
  "$home/starter" "$home" back > /dev/null || true
  until "$home/starter" "$home" status | grep -qx "state stopped"; do
    sleep 0.2
    "$home/starter" "$home" back > /dev/null || true
  done
  rm "$work/fails-one" "$work/fails-two"
  current="$("$home/starter" "$home" status | sed -n 's/^version //p')"
  ask 0 start "$current"
  [ "$(sed -n 's/^proven //p; s/^trial //p' "$home/run")" = "$current" ] || fail "a starter that has given up is not woken"
  echo "rescue_trial: a starter that has given up ok"
}

part_cannot_start() {
  with_pinned
  RESCUE_LOOK_S=1 ask 2 start "${version[slow]}"
  grep -q "did not answer in 1 s" "$work/said" || fail "a look that hangs is not named"
  head -n 3 "$home/app/${version[two]}" > "$work/cut"
  cp "$home/app/${version[two]}" "$work/whole"
  install -m 700 "$work/cut" "$home/app/${version[two]}"
  ask 2 pin "${version[two]}"
  grep -q "its file is damaged" "$work/said" || fail "a cut file is called whole"
  install -m 700 "$work/whole" "$home/app/${version[two]}"
  runs one "a look that hangs and a file that was cut"
}

part_bad() {
  with_pinned
  touch "$work/fails-two"
  ask 2 start "${version[two]}"
  grep -q "the starter went back to ${version[one]}" "$work/said" || fail "a bad version is called good"
  comes_back one "a version that ends at once is no success"
  rm "$work/fails-two"
  ask 0 open
  "$home/starter" "$home" status | grep -qx "frozen no" || fail "open does not open"
}

part_table() {
  with_pinned
  stop_all
  printf garbage > "$home/app/versions"
  ask 2 start "${version[two]}"
  [ "$(tail -n 1 "$work/starts")" = one ] && grep -qE '^run [0-9]+ ready ' "$home/run" || fail "with a damaged table nothing runs"
  echo "rescue_trial: a damaged table still brings up what ran last ok"
}

part_hung_starter() {
  with_pinned
  kill -STOP "$(cat "$work/starter.pid")"
  RESCUE_END_S=1 ask 0 start "${version[two]}"
  runs two "a starter that hangs"
}

part_nothing_is_ended() {
  local before
  with_pinned
  before="$(app)"
  mv "$home/begin" "$work/begin.away"
  ask 2 start pinned
  mv "$work/begin.away" "$home/begin"
  mv "$home/starter" "$work/starter.away"
  printf junk > "$home/starter"
  chmod 755 "$home/starter"
  ask 2 start "${version[two]}"
  rm "$home/starter"
  mv "$work/starter.away" "$home/starter"
  [ "$(app)" = "$before" ] && kill -0 "$before" || fail "a factory was ended that could not be started again"
  runs one "what could not be started again is not ended"
}

part_link() {
  ln -s "$home" "$work/link"
  sed -i 's#"$WORK/home" run#"$WORK/link" run#' "$home/begin"
  with_pinned
  kill -STOP "$(app)"
  ask 0 start pinned
  runs one "a starter that got its folder through a link"
}

parts=("${@:2}")
[ "${#parts[@]}" != 0 ] || parts=(plain refused mute killed nothing_starts hung service_lies held given_up cannot_start bad table hung_starter nothing_is_ended link)
for name in "${parts[@]}"; do
  stop_all
  rm -rf -- "${work:?}"/*
  set_up "$1"
  "part_$name"
done
echo "rescue_trial: ok"
