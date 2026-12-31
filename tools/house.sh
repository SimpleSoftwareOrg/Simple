#!/usr/bin/env bash
# tools/house.sh policy PACKAGE...: prints what the gate needs to hold these packages to the rules of the house (no comment, no macro, no name under
# 3 letters, a tag on every struct and union typedef; gate/docs/structure.md, `[global] house_rules`), for `debt.sh --policy`. The folders are those of
# [limits] in tools/evscopes.toml: a path stands for all below it, and the longer of a checked and an exempt path decides. A package in
# neither, or without a .c file (the gate has no facts of headers alone), is left out; nothing is printed when none stays.
# tools/house.sh check BASE: what the gate cannot say, over the whole work tree. A C file added since BASE lies in one of the two lists
# (file-without-limits-scope), and no struct or union typedef is without a tag and no array has a typedef, in the exempt folders too
# (untagged, array-typedef): the gate tells the types of calls apart by them. Only a file below tests/ includes ctest/ctest.h (ctest-outside-tests),
# and the list CTEST_SUITE of a test in a checked folder has at most 30 lines (suite-length): then the test is cut in two.
# Exit 0: nothing found; 1: findings, one a line; 2: the lists or the tree cannot be read.
set -uo pipefail
export LC_ALL=C
stop() { echo "house: $1" >&2; exit 2; }
usage() { echo "usage: tools/house.sh policy PACKAGE... | check BASE" >&2; exit 2; }

read_lists() { # checked<TAB>PATH and exempt<TAB>PATH of [limits]
    awk '
        function refuse(why) { print "house: " FILENAME ":" FNR ": " why > "/dev/stderr"; refused = 1; exit 2 }
        /^[ \t]*(#.*)?$/ { next }
        key == "" && /^\[/ { inside = $0 == "[limits]"; if (inside && tables++) refuse("[limits] stands twice"); next }
        !inside { next }
        {
            rest = $0
            if (key == "") {
                if (!match(rest, /^(checked|exempt) = \[/)) refuse("expected checked = [ or exempt = [")
                key = $1; rest = substr(rest, RLENGTH + 1)
                if (key in had) refuse(key " stands twice")
                had[key] = 1
            }
            while (match(rest, /^[ \t]*"[^"]*"[ \t]*(,|$|\])/)) {
                split(rest, part, "\""); path = part[2]
                if (path !~ /^[A-Za-z0-9_][A-Za-z0-9_.-]*(\/[A-Za-z0-9_][A-Za-z0-9_.-]*)*$/) refuse("no path of a folder: \"" path "\"")
                if (path in lists) refuse(path " stands twice")
                lists[path] = key; print key "\t" path
                rest = substr(rest, substr(rest, RLENGTH, 1) == "]" ? RLENGTH : RLENGTH + 1)
            }
            if (rest ~ /^[ \t]*\]$/) key = ""
            else if (rest !~ /^[ \t]*$/) refuse("not read: " rest)
        }
        END { if (!refused && (key != "" || !("checked" in had) || !("exempt" in had))) refuse("[limits] is not whole") }' tools/evscopes.toml
}

place() { # place LISTS < PATHS: PLACE<TAB>PATH, PLACE is checked, exempt or none
    awk -F'\t' '
        FNR == NR { kind[$2] = $1; next }
        { path = $0; while (!(path in kind) && sub(/\/[^\/]*$/, "", path)) {} print ((path in kind) ? kind[path] : "none") "\t" $0 }' <(printf '%s\n' "$1") -
}

c_files() { git -c core.quotePath=false ls-files --cached --others --exclude-standard -- "$@" | grep -E '\.[ch]$' || [ "${PIPESTATUS[0]}" = 0 ]; }

policy() {
    local folders package file checked=() exempt
    folders="$( { printf '%s\n' "$@"; awk -F'\t' '$1 == "checked" { print $2 }' <<< "$lists"; } | sort -u | place "$lists" | sed -n 's/^checked\t//p')" || return 2
    while IFS= read -r file; do
        [ -n "$file" ] || continue
        for package in "$@"; do
            case "$file/" in "$package"/*) ;; *) continue ;; esac
            if c_files "$file" | grep '\.c$' > /dev/null; then checked+=("$file"); fi
            break
        done
    done <<< "$folders"
    [ "${#checked[@]}" -gt 0 ] || return 0
    exempt="$(awk -F'\t' '$1 == "exempt" { printf "%s\"%s\"", between, $2; between = ", " }' <<< "$lists")"
    printf '[global]\nhouse_rules = [%s]\nhouse_rules_exempt = [%s]\n' "$(printf '%s\n' "${checked[@]}" | awk '{ printf "%s\"%s\"", between, $0; between = ", " }')" "$exempt"
}

lines() { # lines NAME PATTERN WHY [LEFT-OUT...]: a finding for each line of C that the pattern fits
    local found code=0
    found="$(git -c core.quotePath=false grep --untracked -nE "$2" -- 'lib/*.[ch]' 'apps/*.[ch]' 'systems/*.[ch]' 'tools/*.[ch]' ':!tools/tests/fixtures' "${@:4}")" || code=$?
    [ "$code" -le 1 ] || stop "git grep failed"
    [ -z "$found" ] || sed -E "s/^([^:]*:[0-9]+):.*/$1 \1: $3/" <<< "$found"
}

suites() { # the lists of tests in checked folders that are too long
    local files
    mapfile -t files < <(grep '/tests/' <<< "$now" | place "$lists" | sed -n 's/^checked\t//p')
    [ "${#files[@]}" -gt 0 ] || return 0
    printf '%s\0' "${files[@]}" | xargs -0 awk '
        FNR == 1 { first = 0 }
        /^CTEST_SUITE\(/ { first = FNR }
        first && /\)[ \t]*;?[ \t]*$/ {
            if (FNR - first >= 30) print "suite-length " FILENAME ":" first ": " FNR - first + 1 " lines, limit 30; cut the test in two"
            first = 0
        }'
}

check() {
    local before now found
    before="$(git -c core.quotePath=false ls-tree -r --name-only "$1^{commit}")" || stop "no such revision: $1"
    now="$(c_files)" || stop "git cannot list the files"
    found="$(
        place "$lists" <<< "$now" | sed -n 's/^none\t//p' | awk 'FNR == NR { old[$0] = 1; next } $0 != "" && !($0 in old)' <(printf '%s\n' "$before") - |
            sed "s/^\(.*\)$/file-without-limits-scope \1: new, and in no list of [limits] in tools\/evscopes.toml/"
        lines untagged '^[[:space:]]*typedef[[:space:]]+((const|volatile)[[:space:]]+)*(struct|union)[[:space:]]*(__attribute__[[:space:]]*\(\(.*\)\)[[:space:]]*)?(\{|$)' \
            'a struct or union typedef without a tag'
        lines array-typedef '^[[:space:]]*typedef[^{(;]*\[[^;{]*\][[:space:]]*;' 'an array with a typedef; put it into a struct with a tag'
        lines ctest-outside-tests '^[[:space:]]*#[[:space:]]*include[[:space:]]*"ctest\/ctest\.h"' 'only a file below tests\/ is a test' ':!*/tests/*'
        suites
    )" || return 2
    [ -z "$found" ] || printf '%s\n' "$found"
    echo "house: $(grep -c . <<< "$now") C files, $(grep -c . <<< "$found") findings"
    [ -z "$found" ]
}

way="${1:-}"
[ "$#" -ge 2 ] || usage
shift
root="$(git rev-parse --show-toplevel)" || stop "not inside a git work tree"
cd "$root" || stop "cannot enter $root"
lists="$(read_lists)" || exit 2
case "$way" in
    policy) policy "$@" ;;
    check) [ "$#" = 1 ] || usage; check "$1" ;;
    *) usage ;;
esac
