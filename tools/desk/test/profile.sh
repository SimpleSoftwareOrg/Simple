#!/bin/bash
# profile.sh keep, good and back, without a guest. Each is ended hard before and after every program that it calls, and then called again: there is always exactly
# one right profile, and never a guess. Usage: DESK_HOME=... test/profile.sh
set -euo pipefail
here=$(cd "$(dirname "$0")/.." && pwd)
. "$here/lib.sh"
wrong() { echo "  FAILED  $*"; exit 1; }
mkdir -p "$DESK_HOME"
work=$(mktemp -d "$DESK_HOME/profile-test.XXXXXX")
trap 'rm -rf "$work"' EXIT
disk=$work/profile.qcow2 checked=0
mkdir "$work/shims" "$work/quick"
ln -s "$(command -v true)" "$work/quick/sync" # a hard end of a program does not lose what is not on the disk yet; only a power cut does, and that is not tested
real() { case $1 in sync) command -v true ;; *) command -v "$1" ;; esac; }
for name in cp cmp mv rm sync; do # each counts, and ends its caller hard at the call that is asked for
  cat > "$work/shims/$name" << SHIM
#!/bin/bash
exec 9>&-  # the lock ends with the caller
count=\$((\$(cat "$work/count") + 1))
echo \$count > "$work/count"
[ "\$count \$KILL_WHEN" != "\$KILL_AT before" ] || { kill -9 \$PPID; exit 1; }
$(real "$name") "\$@" || exit \$?
[ "\$count \$KILL_WHEN" != "\$KILL_AT after" ] || kill -9 \$PPID
SHIM
  chmod +x "$work/shims/$name"
done
tool() { PATH="$work/quick:$PATH" "$here/profile.sh" "$1" "$disk" > "$work/said" 2>&1; }
broken() { echo 0 > "$work/count"; { KILL_AT=$2 KILL_WHEN=$3 PATH="$work/shims:$PATH" "$here/profile.sh" "$1" "$disk"; } > "$work/said" 2>&1; }
fresh() { rm -f "$disk"*; echo old > "$disk"; }
use() { echo used > "$disk.state"; echo new > "$disk"; } # what start.sh and the guest do
only() { # only WORD WHERE: this is the profile, and nothing else is left
  [ "$(cat "$disk")" = "$1" ] || wrong "$2: the profile is $(cat "$disk"), not $1"
  [ "$(ls "$work" | grep -c '^profile')" = 1 ] || [ "$(ls "$work" | grep '^profile')" = "$(printf 'profile.qcow2\nprofile.qcow2.state.new')" ] || wrong "$2: left over: $(ls "$work" | grep '^profile' | tr '\n' ' ')"
  checked=$((checked + 1))
}
# each STEP: ended hard at call 1, 2, ... before and after, until the step gets to its end
each() {
  local step=$1 prepare=$2 judge=$3 at when calls
  for when in before after; do
    for ((at = 1; ; at++)); do
      [ $at -le 50 ] || wrong "$step fails also when nobody ends it: $(cat "$work/said")"
      fresh
      $prepare
      if broken "$step" $at $when; then break; fi
      [ -f "$disk" ] || wrong "$step, ended $when call $at: no profile"
      $judge "$step, ended $when call $at"
    done
    calls=$((at - 1))
    [ $calls -ge 4 ] || wrong "$step was ended at $calls calls only"
    echo "  ok  $step: ended hard $when each of its $calls calls"
  done
}
nothing() { :; }
kept() { tool keep || wrong "keep: $(cat "$work/said")"; }
ran() { kept; use; }
after_keep() { # never used: the old one, whatever the state says
  [ "$(cat "$disk")" = old ] || wrong "$1: the profile was changed"
  tool back || wrong "$1: $(cat "$work/said")"
  only old "$1"
}
after_good() { # ended before the decision was written: the caller says good again. After it: the same
  tool good || wrong "$1: $(cat "$work/said")"
  only new "$1"
}
after_back() {
  tool back || wrong "$1: $(cat "$work/said")"
  only old "$1"
}
crossed_good() { # good was ended, and somebody says back: the state decides, not the last word
  local state
  state=$(cat "$disk.state" 2> /dev/null || echo none)
  tool back || true
  case $state in good | none) only new "$1, then back" ;; *) only old "$1, then back" ;; esac
}
crossed_back() {
  local state
  state=$(cat "$disk.state" 2> /dev/null || echo none)
  tool good || true
  case $state in back | none) only old "$1, then good" ;; *) only new "$1, then good" ;; esac
}
echo "== a new one"
"$here/profile.sh" new "$work/key" "$disk" > /dev/null || wrong "no new profile"
[ "$(stat -c %a "$work/key" "$disk" | sort -u)" = 600 ] && desk_profile_opens "$disk" "$work/key" || wrong "the new profile does not open with its key"
"$here/profile.sh" new "$work/key" "$disk" > /dev/null 2>&1 && wrong "a profile was overwritten"
[ "$(ls "$work" | grep -c '^profile')" = 1 ] || wrong "new leaves something behind"
echo "  ok  new: 0600, opens with its key, never overwritten"
echo "== one after the other"
fresh; kept; [ "$(stat -c %a "$disk.before" "$disk.state" | sort -u)" = 600 ] || wrong "the copy or the state is open to others"
tool keep && wrong "a second copy was made"
use; tool good || wrong "$(cat "$work/said")"; only new "good"
fresh; ran; tool back || wrong "$(cat "$work/said")"; only old "back"
fresh; echo x > "$disk.before"; tool keep && wrong "a copy that nobody knows was overwritten"; rm -f "$disk.before"
echo what > "$disk.state"; for word in keep good back; do tool $word && wrong "$word went on with an unknown state"; done
fresh; ran; rm -f "$disk.before"; tool back && wrong "back without a copy"; [ "$(cat "$disk.state")" = used ] || wrong "the state was changed"
fresh; ( exec 9> "$DESK_LOCK"; flock 9; tool keep ) && wrong "a copy was made while a guest runs"
echo "  ok  keep, good, back; a second copy, a strange copy, an unknown state, a missing copy and a running guest are refused"
echo "== ended hard at every step"
each keep nothing after_keep
each good ran after_good
each good ran crossed_good
each back ran after_back
each back ran crossed_back
echo "  ok  $checked endings judged, to the end"
