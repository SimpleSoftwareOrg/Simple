#!/bin/sh
# librarysheet.sh on a small fixture tree that this script writes into a temporary folder.
set -u
LC_ALL=C
export LC_ALL
sheet=$(cd "$(dirname "$0")/.." && pwd)/librarysheet.sh
tree=$(mktemp -d)
trap 'rm -rf "$tree"' EXIT
trap 'exit 130' INT TERM
failed=0

fail() { echo "librarysheet_test: $1"; failed=1; }
has() { grep -qF -- "$2" "$1" || fail "$1 lacks: $2"; }
lacks() { ! grep -qF -- "$2" "$1" || fail "$1 has: $2"; }
run() { sh "$sheet" --root "$tree" "$@" > "$tree/out" 2> "$tree/err"; }
module() {
    mkdir -p "$tree/lib/$1"
    printf 'c_library(name = "%s", headers = ["%s.h"])\n' "${2:-${1##*/}}" "${1##*/}" > "$tree/lib/$1/BUCK"
}

module ds/pool
printf '# lib/ds/pool\n\nA pool of `things`. More text.\n' > "$tree/lib/ds/pool/README.md"
cat > "$tree/lib/ds/pool/pool.h" <<'END'
/* a comment with ; and { braces */
#ifndef POOL_H
#define POOL_H
#define POOL_SUM(a, b) \
    ((a) + (b))
typedef struct pool_memory {
    void *bytes;
    uint32_t (*hash)(const void *key);
} pool_memory;
typedef void (*pool_visit)(void *context,
                           uint32_t at);
typedef enum pool_rc { POOL_OK, POOL_FULL } pool_rc;
_Static_assert(sizeof(pool_memory) == 16, "{");
pool_rc pool_put(pool_memory *memory,
                 const void *key,   // the key; not ended here }
                 uint32_t length);
static inline uint32_t pool_twice(uint32_t value) {
    if (value) {
        return value * 2u;
    }
    return '{';
}
#endif
END
module fmt/bare
printf '/* lib/fmt/bare/bare.h: reads bare things. Level L3. */\nvoid bare_read(void);\n' > "$tree/lib/fmt/bare/bare.h"
module io/bundle cacert
printf '# the certificate bundle.\nc_embed(name = "cacert")\n' > "$tree/lib/io/bundle/BUCK"
module mod/call
printf '# call: the module that takes a call. It does more.\n' > "$tree/lib/mod/call/README.md"
module mod/call/catalog catalog

run write || fail "write failed: $(cat "$tree/err")"
index=$tree/docs/library-index.txt
has "$index" "(5 modules)"
has "$index" "pool A pool of things"
has "$index" "bare reads bare things"
has "$index" "bundle [//lib/io/bundle:cacert] the certificate bundle"
has "$index" "call the module that takes a call"
has "$index" "mod/call"
has "$index" "## Write this / not that"
run check || fail "check is red on a fresh index"

run show pool || fail "show failed: $(cat "$tree/err")"
has "$tree/out" "== //lib/ds/pool:pool"
has "$tree/out" "pool_rc pool_put(pool_memory *memory, const void *key, uint32_t length);"
has "$tree/out" "static inline uint32_t pool_twice(uint32_t value);"
has "$tree/out" "typedef void (*pool_visit)(void *context, uint32_t at);"
has "$tree/out" "pool_memory.uint32_t (*hash)(const void *key);"
lacks "$tree/out" "return"
lacks "$tree/out" "Static_assert"
lacks "$tree/out" "POOL_SUM"
[ "$(grep -c ';$' "$tree/out")" = 4 ] || fail "show printed another number of signatures than 4"
run show lib/io/bundle || fail "show of a module without header failed"
has "$tree/out" "no header in the module's folder"

module ds/late
printf '# late: a module added after the index was written\n' > "$tree/lib/ds/late/README.md"
run check && fail "check is green on a stale index"
has "$tree/err" "out of date"

rm "$tree/lib/ds/late/README.md"
run index && fail "a module without a purpose passed"
has "$tree/err" "lib/ds/late: no README"
rm "$tree/lib/ds/late/BUCK"
run index && fail "a folder without BUCK passed"
has "$tree/err" "lib/ds/late has no BUCK file"
rmdir "$tree/lib/ds/late"

printf 'void open_ended(void) {\n' > "$tree/lib/ds/pool/broken.h"
run show pool && fail "a header that cannot be followed passed"
has "$tree/err" "cannot be read"
run show nothing && fail "an unknown module passed"

[ "$failed" = 0 ] || exit 1
echo "librarysheet_test: passed"
