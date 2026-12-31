#!/usr/bin/env bash
# zip-one.sh ZIP NAME < CONTENT: writes a zip file that holds one file, without packing it. For the tests that stand in for GitHub's artifacts.
set -euo pipefail
export LC_ALL=C
[ "$#" = 2 ] && [ -n "$2" ] || { echo "usage: zip-one.sh ZIP NAME < CONTENT" >&2; exit 2; }
content="$(mktemp)"
trap 'rm -f "$content"' EXIT
cat > "$content"
number() { # number BYTES VALUE: the lowest byte first
  local at
  for ((at = 0; at < $1; at++)); do printf "\\x$(printf %02x $((($2 >> (8 * at)) & 255)))"; done
}
bytes="$(wc -c < "$content")"
about() { # what stands in the head of the file and in the list at the end: version 2.0, no flag, not packed, 1 January 1980, the check sum, the sizes
  number 2 20; number 2 0; number 2 0; number 2 0; number 2 33
  gzip -c "$content" | tail -c 8 | head -c 4
  number 4 "$bytes"; number 4 "$bytes"; number 2 "${#1}"; number 2 0
}
{
  printf 'PK\003\004'; about "$2"; printf '%s' "$2"; cat "$content"
  printf 'PK\001\002'; number 2 20; about "$2"; number 2 0; number 2 0; number 2 0; number 4 0; number 4 0; printf '%s' "$2"
  printf 'PK\005\006'; number 2 0; number 2 0; number 2 1; number 2 1; number 4 $((46 + ${#2})); number 4 $((30 + ${#2} + bytes)); number 2 0
} > "$1"
