#!/usr/bin/env bash
# tools/dump/golden/full.sh BIN [GOLDEN]: the new side against the full-size old goldens of phase 6 (plan/wave5/port.md
# section 9, T694a). BIN holds release builds of convert_check and check_dump_new (//tools/convert/check) and parity_new
# (//tools/parity/new). GOLDEN (default $SIMPLE_GOLDEN, else /data/simple-cache/golden) holds the files that
# tools/dump/golden/full.sha256 names, recorded from the tag wave5-old-final (README.md). Local and nightly evidence only:
# without GOLDEN the check is skipped (exit 77, one line saying so), never passed. For each log (days365, fill): its files
# match full.sha256; the old log converts (result OK); the new dump of the converted file equals the old dump; every read
# sweep case gives the old transcript on parity_new (with the text room of a "nearly full" warning masked on both sides,
# ruling CR, and the stamps of a sync status reply a minute earlier, the new runner's boot lead, ruling CU6 (2)); a day of ticks gives the old transcript and the old dump after it. Work files go under $TMPDIR.
# FULL_GOLDEN_LOGS picks the logs (default "days365 fill").
# Exit 0: all equal; 1: a difference (printed); 2: usage or a missing program; 77: no goldens.
set -uo pipefail
export LC_ALL=C
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
[ $# -ge 1 ] && [ $# -le 2 ] || { echo "usage: tools/dump/golden/full.sh BIN [GOLDEN]" >&2; exit 2; }
bin="$1"
golden="${2:-${SIMPLE_GOLDEN:-/data/simple-cache/golden}}"
if [ ! -d "$golden/days365" ] && [ ! -d "$golden/fill" ]; then
    echo "full-golden: SKIP: no full-size goldens at $golden (local and nightly evidence only; see tools/dump/golden/README.md)"
    exit 77
fi
for program in convert_check check_dump_new parity_new; do
    [ -x "$bin/$program" ] || { echo "full-golden: $bin/$program is not an executable program" >&2; exit 2; }
done
(cd "$golden" && sha256sum --quiet --strict -c "$here/full.sha256") || {
    echo "full-golden: FAIL: the goldens at $golden differ from tools/dump/golden/full.sha256"; exit 1; }
work="$(mktemp -d "${TMPDIR:-/tmp}/full-golden.XXXXXX")" || exit 2
trap 'rm -rf "$work"' EXIT
failed=0
fail() { echo "full-golden: FAIL: $*"; failed=$((failed + 1)); }
masked() { sed -E 's/and [0-9]+ bytes of text\./and N bytes of text./g' "$1"; }

boot_lead() { # boot_lead OLD NEW: every differing line is a sync status reply whose stamps are the old ones less exactly
    # the new runner's boot lead of a minute (ruling CU6 (2)); prints the count of such lines
    python3 -I - "$1" "$2" <<'PY'
import datetime, re, sys
old, new = (open(path, encoding="utf-8", errors="surrogateescape").read().split("\n") for path in sys.argv[1:3])
stamp = re.compile(r"(last successful pull|last failure) (\d{4}-\d\d-\d\d \d\d:\d\d)")
def earlier(match):
    moved = datetime.datetime.strptime(match.group(2), "%Y-%m-%d %H:%M") - datetime.timedelta(minutes=1)
    return match.group(1) + " " + moved.strftime("%Y-%m-%d %H:%M")
pairs = [(a, b) for a, b in zip(old, new) if a != b]
good = len(old) == len(new) and all("outside systems." in a and stamp.sub(earlier, a) == b for a, b in pairs)
print(len(pairs) if good else -1)
PY
}

same() { # same NAME OLD NEW: the two files equal or differ only by the boot lead, else the first lines that differ
    local moved
    cmp -s "$2" "$3" && return
    moved="$(boot_lead "$2" "$3")"
    if [ "$moved" -gt 0 ]; then
        echo "full-golden: $1: $moved sync status lines a minute earlier (the boot lead, ruling CU6 (2))"
    else
        fail "$1 differs from the golden ($(diff "$2" "$3" | grep -c '^[<>]') lines)"
        diff "$2" "$3" | head -n 10
    fi
}

one_log() { # one_log NAME
    local name="$1" g="$golden/$1" w="$work/$1" case
    mkdir -p "$w/new" "$w/out"
    "$bin/convert_check" "$g/log" club.dlog "$w/new" events.raw > "$w/convert.out" 2>&1
    grep -q '^result OK' "$w/convert.out" || { fail "$name: the conversion did not end OK"; cat "$w/convert.out"; return; }
    "$bin/check_dump_new" "$w/new" events.raw "$w/derived" > "$w/new.dump" 2> "$w/dump.err" || fail "$name: check_dump_new failed"
    same "$name dump" "$g/old.dump" "$w/new.dump"
    for case in "$g"/sweep/cases/*.case; do
        rm -rf "$w/run" && cp -r "$w/new" "$w/run"
        "$bin/parity_new" run "$case" "$w/run" "$w/out/sweep.transcript" > /dev/null 2>&1 || true
        masked "$g/sweep/old/$(basename "$case" .case).transcript" > "$w/out/old.masked"
        masked "$w/out/sweep.transcript" > "$w/out/new.masked"
        same "$name sweep $(basename "$case" .case)" "$w/out/old.masked" "$w/out/new.masked"
    done
    rm -rf "$w/run" && cp -r "$w/new" "$w/run"
    "$bin/parity_new" run "$g/ticks/day.case" "$w/run" "$w/out/ticks.transcript" > /dev/null 2>&1 || fail "$name: the day of ticks did not run"
    same "$name day of ticks" "$g/ticks/old.transcript" "$w/out/ticks.transcript"
    "$bin/check_dump_new" "$w/run" events.raw "$w/derived.after" > "$w/after.dump" 2> /dev/null || fail "$name: check_dump_new after the day failed"
    same "$name dump after the day" "$g/ticks/old_after.dump" "$w/after.dump"
    rm -rf "$w"
    echo "full-golden: $name done"
}

for name in ${FULL_GOLDEN_LOGS:-days365 fill}; do one_log "$name"; done
[ "$failed" -eq 0 ] || { echo "full-golden: $failed differences"; exit 1; }
echo "full-golden: every full-size log equals its golden"
