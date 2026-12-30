#!/bin/sh
# The library sheet (README.md): index [TIER...] | show MODULE...; --root DIR names another tree.
set -eu
LC_ALL=C
export LC_ALL
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
width=80

die() { echo "librarysheet: $*" >&2; exit 2; }

if [ "${1:-}" = --root ]; then
    [ "$#" -ge 2 ] || die "--root needs a folder"
    root=$2
    shift 2
fi
command=${1:-}
[ "$#" -eq 0 ] || shift
[ -d "$root/lib" ] || die "no folder lib below $root"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
trap 'exit 130' INT TERM

# Every folder below lib with a BUCK file is a module; a folder lib/TIER/NAME without any is an error.
find_modules() {
    (cd "$root" && find lib -name tests -prune -o -name BUCK -type f -print) | sed 's|/BUCK$||' | sort > "$work/modules"
    [ -s "$work/modules" ] || die "no module below lib"
    (cd "$root" && find lib -mindepth 2 -maxdepth 2 -type d -print) | sort > "$work/folders"
    while read -r folder; do
        grep -qE "^$folder(/|\$)" "$work/modules" || die "$folder has no BUCK file: not a module the sheet can read"
    done < "$work/folders"
}

# The target a module is named by: the one with the folder's name, else the first one of its BUCK file.
target_of() {
    names=$(sed -nE 's/(^|.*[( ,])name *= *"([^"]+)".*/\2/p' "$root/$1/BUCK")
    [ -n "$names" ] || die "$1/BUCK names no target"
    if printf '%s\n' "$names" | grep -qx "${1##*/}"; then
        echo "${1##*/}"
    else
        printf '%s\n' "$names" | head -n 1
    fi
}

purpose_of() {
    found=
    [ ! -f "$root/$1/README.md" ] || found=$(awk -v kind=readme -f "$here/purpose.awk" "$root/$1/README.md")
    for header in "$root/$1/${1##*/}.h" "$root/$1"/*.h "$root/$1"/tests/*.h; do
        [ -z "$found" ] && [ -f "$header" ] || continue
        found=$(awk -v kind=header -f "$here/purpose.awk" "$header")
    done
    [ -n "$found" ] || found=$(awk -v kind=buck -f "$here/purpose.awk" "$root/$1/BUCK")
    [ -n "$found" ] || found="(no purpose stated)"
    printf '%s\n' "$found" | awk -v width="$width" '{
        if (length($0) > width) { s = substr($0, 1, width + 1); sub(/ [^ ]*$/, "", s); $0 = substr(s, 1, width) }
        sub(/[ :;,(]+$/, ""); print }'
}

# Without a TIER the whole of lib and the table; a TIER is a folder directly below lib.
index() {
    find_modules
    for tier in "$@"; do
        [ -d "$root/lib/$tier" ] && [ "${tier#*/}" = "$tier" ] && [ "${tier#.}" = "$tier" ] || die "no tier $tier below lib"
    done
    [ "$#" -eq 0 ] || {
        for tier in "$@"; do grep "^lib/$tier/" "$work/modules"; done | sort -u > "$work/chosen"
        mv "$work/chosen" "$work/modules"
    }
    echo "Library modules of lib/ ($(wc -l < "$work/modules" | tr -d ' ') modules${*:+ in $*}), made from the tree by tools/librarysheet/librarysheet.sh index."
    echo "Reuse these before you write a container or helper. Signatures: sh tools/librarysheet/librarysheet.sh show NAME..."
    echo "A line 'name purpose' under '## lib/TIER' is the Buck label //lib/TIER/name:name unless a label follows the name."
    tier=
    : > "$work/catalogs"
    while read -r module; do
        rest=${module#lib/}
        case $rest in
        */catalog)
            target=$(target_of "$module")
            [ "$target" = catalog ] || die "$module: a catalog module without the target catalog"
            echo "${rest%/catalog}" >> "$work/catalogs"
            continue
            ;;
        esac
        target=$(target_of "$module")
        purpose=$(purpose_of "$module")
        if [ "${rest%%/*}" != "$tier" ]; then
            tier=${rest%%/*}
            printf '\n## lib/%s\n' "$tier"
        fi
        name=${rest#*/}
        label=
        [ "$target" = "${name##*/}" ] || label=" [//$module:$target]"
        printf '%s%s %s\n' "$name" "$label" "$purpose"
    done < "$work/modules"
    if [ -s "$work/catalogs" ]; then
        printf '\n## Event catalogs (the events a module speaks), label //lib/NAME/catalog:catalog\n'
        tr '\n' ' ' < "$work/catalogs" | sed 's/ $//'
        echo
    fi
    echo
    [ "$#" -gt 0 ] || cat "$here/write-this.md"
}

# NAME is lib/TIER/NAME, TIER/NAME or the last part alone; a last part that several modules have shows them all.
show() {
    [ "$#" -gt 0 ] || die "show needs a module name"
    find_modules
    for wanted in "$@"; do
        wanted=${wanted#//}
        wanted=${wanted%%:*}
        grep -E "^(lib/([^/]+/)?)?$wanted\$" "$work/modules" > "$work/hits" || die "no module $wanted"
        while read -r module; do
            echo "== //$module:$(target_of "$module")"
            headers=0
            for header in "$root/$module"/*.h; do
                [ -f "$header" ] || continue
                headers=1
                echo "-- ${header#"$root"/}"
                awk -f "$here/signatures.awk" "$header" > "$work/signatures" || die "${header#"$root"/}: cannot be read"
                cat "$work/signatures"
            done
            [ "$headers" = 1 ] || echo "(no header in the module's folder; see $module/BUCK)"
        done < "$work/hits"
    done
}


case $command in
index) index "$@" > "$work/index"; cat "$work/index" ;;
show) show "$@" ;;
*) die "usage: librarysheet.sh [--root DIR] index [TIER...] | show MODULE..." ;;
esac
