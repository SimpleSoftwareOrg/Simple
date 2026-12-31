#!/usr/bin/env bash
# The shape of the boundary between a program and an application that it loads as one file (lib/drv/rootapp/README.md):
#   bash tools/evshape.sh check|write|list [ROOT] [KNOWN]
# From root_config on it follows every field, pointer, parameter and result through the headers that both sides include, so the list of what both
# sides read is never kept by hand. The states that the program finds by the name of a selector are further starts: the calls of root_state_named
# say which. With the types go the names and values of all enums of their headers, and of every constant that they name. What the headers do not
# say is in KNOWN (tools/borders/shape_known.tsv).
# `write` writes lib/drv/rootapp/rootapp_shape.h: four numbers over the text of all these declarations (they see two swapped fields, a changed
# parameter, another value of an enum) and a fold of the sizes (it sees another compiler or another width). Place, length and packing of a field
# follow from the two. An order changed only inside what the program keeps for itself is not in these numbers, so no source of an application that
# is built as a file may include rootsetup.h, on whatever way. `list` prints the declarations.
# Exit 0: the file is the one that `write` would write; 1: it is not, or an application reads the host's header; 2: something is not understood.
if [ -z "${BASH_VERSION:-}" ]; then echo "evshape.sh: run it with bash" >&2; exit 2; fi
set -euo pipefail
export LC_ALL=C
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
way=${1:-}
case $way in check | write | list) ;; *) echo "usage: evshape.sh check|write|list [ROOT] [KNOWN]" >&2; exit 2 ;; esac
known=$(realpath -e -- "${3:-$here/borders/shape_known.tsv}") || exit 2
cd "${2:-.}" || exit 2
start=lib/drv/root/root.h file=lib/drv/rootapp/rootapp_shape.h
if [ ! -e "$start" ] && [ ! -e "$file" ]; then echo "shape: no application is loaded from a file here; nothing checked"; exit 0; fi
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT

{
  find lib/drv -mindepth 3 -maxdepth 3 -path 'lib/drv/root*/src/*.c' -printf 'source %p\n' | sort
  { find apps systems -name BUCK -exec grep -lF 'c_shared(' {} + 2>> "$work/errors" || true; } | sed 's,^,shared ,; s,/BUCK$,,' | sort
  { find apps systems -name '*.c' -printf 'file %p\n' 2>> "$work/errors" || true; } | sort
} > "$work/listing"
if grep -v 'No such file or directory' "$work/errors" >&2; then exit 2; fi
awk -v listing="$work/listing" -v known="$known" -v start=root_config -v header="$start" -v host=lib/drv/rootsetup/rootsetup.h \
  -f "$here/borders/text.awk" -f "$here/borders/shape.awk" > "$work/found"
of_kind() { awk -F'\t' -v kind="$1" '$1 == kind { print substr($0, length(kind) + 2) }' "$work/found" | sort -u ${2:+-t$'\t' -k1,1}; }
{ of_kind type | awk '{ name = $2; sub(/:$/, "", name); print name "\t" $0 }' | sort -t$'\t' -k1,1 | cut -f2-; of_kind values; } > "$work/rows"
if [ "$way" = list ]; then cat "$work/rows"; exit 0; fi

digest=$(sha256sum "$work/rows")
{
  printf '#ifndef LIB_DRV_ROOTAPP_ROOTAPP_SHAPE_H\n#define LIB_DRV_ROOTAPP_ROOTAPP_SHAPE_H\n\n'
  of_kind place | sed 's/.*/#include "&"/'
  printf '\nenum { ROOTAPP_FOLD = 131, ROOTAPP_PRIME = 1000003 };\n\nenum {\n'
  for at in 0 1 2 3; do echo "    ROOTAPP_TEXT_$at = $((16#${digest:at*8:8} >> 1)),"; done
  echo "    ROOTAPP_TEXTS = 4,"
  of_kind sized by_name | awk -F'\t' -v before="$(wc -l < "$work/rows")" '
    { here = "ROOTAPP_AFTER_" toupper($1); print "    " here " = (" before " * ROOTAPP_FOLD + sizeof(" $2 ")) % ROOTAPP_PRIME,"; before = here }
    END { print "    ROOTAPP_SHAPE = " before "\n};\n\n#endif" }'
} > "$work/wanted"
if [ "$way" = write ]; then cp "$work/wanted" "$file"; exit 0; fi

[ -r "$file" ] || { echo "shape: error: $file: cannot read" >&2; exit 2; }
ways=$(of_kind way | awk '{ by = ""; for (at = 2; at < NF; at++) by = by (by == "" ? "" : " -> ") $at; print "host-only " $1 ":1: a file of an application reads " $NF " by " (by == "" ? "itself" : by) }')
if [ -n "$ways" ]; then echo "$ways"; exit 1; fi
if ! cmp -s "$file" "$work/wanted"; then
  echo "shape $file:1: what an application in a file and its program both read has changed; run bash tools/evshape.sh write"
  exit 1
fi
echo "shape: $(grep -c 'sizeof(' "$file") structs that both sides read, reached from root_config; the file is current"
