#!/usr/bin/env bash
# The lock files of the event catalogs, judged by the gate (gate/docs/catalog.md):
#   bash tools/evlock.sh lint check grows BASE   every catalog is written in the form that can be locked, its lock file fits it, and against the
#                                                commit BASE a lock only grew
#   bash tools/evlock.sh write FOLDER            writes the lock file of the catalog in FOLDER anew, or leaves it as it is when the catalog has a
#                                                finding. A new catalog begins with a lock file that holds only its first line: lock 1 NAME SCOPE
# The files under tools/ are samples and no catalogs. A catalog is named after its folder, with the names of tools/evscopes.toml.
# Exit 0: nothing found; 1: findings, one a line; 2: something cannot be read, or the tools of the gate are not there.
# Environment: RIGOR_GATE_DIR, RIGOR_CLANG, RIGOR_SYSROOT, RIGOR_MBEDTLS (defaults: the lead's paths), EVLOCK_JOBS (default 3).
if [ -z "${BASH_VERSION:-}" ]; then echo "evlock.sh: run it with bash" >&2; exit 2; fi
set -euo pipefail
export LC_ALL=C
stop() { echo "evlock: error: $1" >&2; exit 2; }
case "$#${1:-} ${2:-} ${3:-}" in
  "4lint check grows") way=check subject=$4 ;;
  "2write ${2:-} ") way=lock subject=${2%/} ;;
  *) echo "usage: evlock.sh lint check grows BASE | write FOLDER" >&2; exit 2 ;;
esac
root=$(git rev-parse --show-toplevel) || stop "not inside a git work tree"
cd "$root"
export RIGOR_GATE_DIR=${RIGOR_GATE_DIR:-/data/simple-cache/gate-debt} RIGOR_CLANG=${RIGOR_CLANG:-/data/simple-cache/gate-tc/llvm/bin/clang-19}
export RIGOR_SYSROOT=${RIGOR_SYSROOT:-/data/simple-cache/gate-tc/sysroot} RIGOR_MBEDTLS=${RIGOR_MBEDTLS:-/data/simple-cache/gate-tc/mbedtls}
[ -f "$RIGOR_GATE_DIR/tools/catalogs.sh" ] || stop "no gate directory with tools/catalogs.sh at $RIGOR_GATE_DIR (RIGOR_GATE_DIR)"
if [ "$way" = lock ]; then
  locks=("$subject"/*.lock)
  [ "${#locks[@]}" != 1 ] || [ ! -f "${locks[0]}" ] || [ -s "${locks[0]}" ] ||
    stop "${locks[0]} is empty, as after a call with \`> ${locks[0]}\`; bring its first line back with git, and call without the arrow"
  [ "${#locks[@]}" = 1 ] && [ -f "${locks[0]}" ] || stop "$subject has no lock file, or several; a new catalog begins with one that holds only: lock 1 NAME SCOPE"
fi
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
names=$work/names said=$work/said

# [systems]: the name of each system folder of an application. The library `clock` has its one place, because the runtime knows it by name.
{
  echo '[systems]' && awk '
    /^\[/ { inside = ($0 ~ /^\[\[application\]\]/); list = 0 }
    !inside { next }
    /^systems *=/ { list = 1 }
    !list || /^#/ { next }
    {
      line = $0
      while (match(line, /[{] *name *= *"[a-z0-9_]+" *, *root *= *"systems\/[a-z0-9_]+" *[}]|"systems\/[a-z0-9_]+"/)) {
        split(substr(line, RSTART, RLENGTH), part, "\"")
        if (part[2] ~ /^systems\//) { folder = part[2]; name = substr(folder, 9) } else { folder = part[4]; name = part[2] }
        if ((folder in name_of) && name_of[folder] != name) { print "evlock: error: tools/evscopes.toml has two names for " folder > "/dev/stderr"; exit 2 }
        if ((name in folder_of) && folder_of[name] != folder) { print "evlock: error: tools/evscopes.toml has two systems " name > "/dev/stderr"; exit 2 }
        if (!(folder in name_of)) print "\"" folder "\" = \"" name "\""
        name_of[folder] = name; folder_of[name] = folder; line = substr(line, RSTART + RLENGTH)
      }
      if (line ~ /[]]/) list = 0
    }' tools/evscopes.toml && printf '\n[reserved_names]\nclock = "lib/mod/clock/catalog"\n'
} > "$names" || stop "tools/evscopes.toml cannot be read"
if [ "$way" = check ]; then # what a link points at was never compared: without this a lock that was one could change in any way
  links=$(git ls-tree -r "$subject" | awk -F'\t' '$1 ~ /^120000 / && $2 ~ /[.]lock$/ && $2 !~ /^tools\/|(^|\/)tests\// { print $2 }') || stop "no such commit: $subject"
  [ -z "$links" ] || stop "a lock file was a link in $subject: ${links//$'\n'/ }"
fi
code=0
bash "$RIGOR_GATE_DIR/tools/catalogs.sh" "$way" "$subject" --names "$names" --without tools --cell simple --jobs "${EVLOCK_JOBS:-3}" > "$said" || code=$?
if [ "$way" = lock ] && [ "$code" = 0 ]; then
  cp "$said" "${locks[0]}"
  echo "evlock: ${locks[0]} is written"
else
  cat "$said"
fi
exit "$code"
