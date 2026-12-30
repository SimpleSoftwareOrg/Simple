#!/usr/bin/env bash
# tools/debtpolicy.sh PACKAGE...: prints the gate's policy of the packages, for `debt.sh --policy`: every callbacks.toml in and below them.
# A callbacks.toml stands beside the BUCK file and names the function pointers that a target of this package calls through (gate/docs/structure.md,
# "Declared callbacks"): a port as TAG.FIELD, a parameter as FUNCTION:PARAMETER. One table a target, one name a line, in the order of the bytes:
#   [module."//lib/drv/treeput:treeput"]
#   callbacks = [
#       "treeput_sys.close",
#   ]
# The gate reports a call that is not named (fnptr-not-constant) and a name that no call uses (stale-callback); a name that the target does not
# define stops it. Nothing else of a policy may stand here, for the other keys switch rules off: no other key, no table of another package,
# and no TAG.*, which would let in the next field unseen. Exit 2: such a line, printed.
set -euo pipefail
export LC_ALL=C
[ "$#" -gt 0 ] || { echo "usage: tools/debtpolicy.sh PACKAGE..." >&2; exit 2; }
files="$(find "$@" -name callbacks.toml | sort -u)" || { echo "debtpolicy: the packages cannot be read" >&2; exit 2; }
[ -n "$files" ] || exit 0
mapfile -t files <<< "$files"
awk '
    function refuse(why) { print "debtpolicy: " FILENAME ":" FNR ": " why > "/dev/stderr"; refused = 1; exit 2 }
    FNR == 1 {
        if (state != "") refuse("the file before it ends inside a table")
        directory = FILENAME; sub(/\/callbacks\.toml$/, "", directory); sub(/^\.\//, "", directory)
        start = "[module.\"//" directory ":"
    }
    /^(#.*)?$/ { next }
    state == "" {
        name = substr($0, length(start) + 1)
        if (index($0, start) != 1 || name !~ /^[A-Za-z0-9_.+-]+"\]$/) refuse("expected " start "TARGET\"]")
        state = "key"; print; next
    }
    state == "key" { if ($0 != "callbacks = [") refuse("expected callbacks = ["); state = "names"; last = ""; print; next }
    $0 == "]" { if (last == "") refuse("a table without a name"); state = ""; print; next }
    {
        if ($0 !~ /^    "[A-Za-z_][A-Za-z0-9_]*[.:][A-Za-z_][A-Za-z0-9_]*",$/) refuse("expected     \"TAG.FIELD\", or     \"FUNCTION:PARAMETER\",")
        if ((last "") >= ($0 "")) refuse("not in order, or twice")
        last = $0; print
    }
    END { if (!refused && state != "") refuse("the file ends inside a table") }' "${files[@]}"
