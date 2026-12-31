#!/usr/bin/env bash
# Tests of tools/evshape.sh: it reaches what is reachable and says what it cannot read; every kind of change of the boundary changes the file; a
# file of an application that can read the host's header is named; this repository's file is current.   bash tools/tests/test_evshape.sh
set -uo pipefail
export LC_ALL=C
here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
shape=$here/../evshape.sh
root=$(cd "$here/../.." && pwd)
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
failed=0 tried=0
bad() { echo "FAIL: $1" >&2; failed=1; }

file=lib/drv/rootapp/rootapp_shape.h start=lib/drv/root/root.h reader=lib/drv/rootsample/src/rootsample.c host=lib/drv/rootsetup/rootsetup.h
base=$work/base tree=$work/tree
mkdir -p "$base/lib/drv/root" "$base/lib/drv/rootapp" "$base/lib/drv/rootsample/src"
cat > "$base/$start" <<'C'
#ifndef ROOT_H
#define ROOT_H
#include <stdint.h>
#include "lib/page.h"
#include "lib/codes.h"
struct root_memory;
struct root_crew;
struct root_wiring;
struct root_wish;
typedef struct root_binding { uint16_t system; uint16_t kind; uint8_t driver; uint8_t rows; uint8_t key[KEY_BYTES]; } root_binding; /* struct unseen { int one; }; */
typedef bool (*root_check_fn)(void *context, const root_problem *problem);
typedef struct root_config {
    const root_binding *bindings;
    root_check_fn check;
    const page *pages[PAGES];
    void (*told)(const struct root_memory *memory, struct root_crew *crew, struct root_wiring *wiring, const struct root_wish *wish);
} root_config;
static inline int32_t root_sum(int32_t left, int32_t right) { return left + right; }
int32_t root_main(const root_config *config);
#endif
C
cat > "$base/lib/page.h" <<'C'
typedef enum { PAGE_PLAIN = 0, PAGE_WIDE } page_form;
typedef struct root_problem { char *text; } root_problem;
typedef struct store secrets;
struct store { uint32_t first; uint32_t second; };
typedef struct page { page_form form; page_file *files; secrets *held; } page;
typedef struct page_file { const char *name; const char *type; } page_file;
typedef struct far_away { uint8_t byte; } far_away;
C
printf 'enum { DRIVER_CLOCK = 1, DRIVER_BLOBS };\nenum { KEY_BYTES = 2 * HALF };\nenum { HALF = 4 };\nenum { UNUSED = 9 };\n' > "$base/lib/codes.h"
printf 'typedef struct keys { uint32_t age; uint32_t seen; } keys;\n' > "$base/lib/keys.h"
printf '#include "lib/keys.h"\nconst keys *keys_of(void *memory) { return root_state_named(memory, "sample.keys", sizeof(keys)); }\n' > "$base/$reader"
{ grep '^handed' "$here/../borders/shape_known.tsv"; printf 'code\troot_binding.driver\tDRIVER_CLOCK\ncode\troot_binding.rows\t-\n'; } > "$work/known.tsv"

changed() { # changed PATH OLD NEW: the tree anew, with OLD in PATH replaced
  mkdir -p "$tree"
  find "$tree" -mindepth 1 -delete
  cp -r "$base/." "$tree/"
  [ $# = 0 ] && return
  grep -qF -- "$2" "$tree/$1" || bad "no '$2' in $1"
  old=$2 new=$3 awk '{ at = index($0, ENVIRON["old"]); if (at) $0 = substr($0, 1, at - 1) ENVIRON["new"] substr($0, at + length(ENVIRON["old"])); print }' "$base/$1" > "$tree/$1"
}
shape() { bash "$shape" "$1" "$tree" "$work/known.tsv" > "$work/said" 2>&1; echo $? > "$work/code"; tried=$((tried + 1)); }
says() { # says EXIT TEXT
  if [ "$(cat "$work/code")" != "$1" ] || ! grep -qF -- "$2" "$work/said"; then bad "wanted exit $1 and '$2', got exit $(cat "$work/code"): $(head -n 2 "$work/said")"; fi
}

# all that can be reached is in the list, and nothing else
changed
shape list
names=$(grep -v '^values' "$work/said" | cut -d: -f1 | paste -sd, -)
[ "$names" = "struct keys,struct page,struct page_file,enum page_form,struct root_binding,function root_check_fn,struct root_config,struct root_problem,alias secrets,struct store" ] || bad "the list: $names"
[ "$(grep -c '^values' "$work/said")" = 4 ] || bad "the enums: $(grep '^values' "$work/said")"

# a missing file, a written one, an old one
shape check
says 2 "$file: cannot read"
shape write
cp "$tree/$file" "$work/before"
grep -qF 'sizeof(struct store)' "$work/before" || bad "no struct store"
shape check
says 0 "the file is current"
changed lib/page.h 'uint32_t first;' 'uint64_t first;'
cp "$work/before" "$tree/$file"
shape check
says 1 "run bash tools/evshape.sh write"

# each change of the boundary changes the file; what is out of reach or a comment does not
while IFS='|' read -r path old new; do
  changed "$path" "$old" "$new"
  shape write
  [ "$(cat "$work/code")" = 0 ] || bad "write after '$new': $(cat "$work/said")"
  ! cmp -s "$tree/$file" "$work/before" || bad "'$new' changes nothing"
done <<EOF
lib/page.h|const char *name; const char *type;|const char *type; const char *name;
lib/page.h|PAGE_PLAIN = 0, PAGE_WIDE|PAGE_WIDE = 0, PAGE_PLAIN
lib/page.h|uint32_t first; uint32_t second;|uint32_t second; uint32_t first;
$start|(void *context, const root_problem|(const root_problem
$start|uint16_t system; uint16_t kind;|uint16_t system; uint32_t kind;
lib/codes.h|DRIVER_CLOCK = 1, DRIVER_BLOBS|DRIVER_BLOBS = 1, DRIVER_CLOCK
lib/codes.h|HALF = 4|HALF = 5
lib/keys.h|uint32_t age; uint32_t seen;|uint32_t seen; uint32_t age;
EOF
while IFS='|' read -r path old new; do
  changed "$path" "$old" "$new"
  shape write
  cmp -s "$tree/$file" "$work/before" || bad "'$new' changes the file: $(head -n 1 "$work/said")"
done <<EOF
lib/page.h|uint8_t byte;|uint16_t byte;
$start|struct unseen|struct seen
lib/page.h|page_form form; |page_form  form;   /* a word */
lib/codes.h|UNUSED = 9|UNUSED = 8
EOF

# what it cannot read is an error
while IFS='|' read -r path old new wanted; do
  changed "$path" "$old" "$new"
  shape check
  says 2 "$wanted"
done <<EOF
lib/page.h|page_file *files;|page_folder *files;|page names page_folder, and no header of the boundary declares it
$start|uint8_t rows;|uint8_t rows; uint8_t state;|root_binding.state is a uint8_t: say with a line \`code\`
$start|uint8_t rows; ||root_binding.rows has a line \`code\`, and the boundary has no such uint8_t
lib/codes.h|DRIVER_CLOCK = 1|DRIVER_TIME = 1|root_binding.driver holds DRIVER_CLOCK, and no header
$reader|sizeof(keys)|size|root_state_named with size
$reader|root_state_named(|evhost_state(|evhost_state reads a state by name
$start|struct root_crew *crew, ||root_crew is in the list of what is only handed back
$start|struct root_crew;|struct root_crew { uint32_t size; };|root_crew is in the list of what is only handed back
$start|#include "lib/page.h"|#include "lib/gone.h"|lib/gone.h: cannot read
lib/keys.h|uint32_t age; uint32_t seen;|uint32_t age; } keys; typedef struct keys { uint32_t seen;|keys is declared in lib/keys.h, too, and in other words
EOF

# a file of an application that is built as a file cannot read what only the program knows
application() { # application SOURCES HEADER: the tree with an application whose part.h has HEADER
  changed
  cp "$work/before" "$tree/$file"
  mkdir -p "$tree/apps/one" "$tree/lib/drv/rootsetup" "$tree/lib/drv/rootpages"
  echo 'struct root_memory { int loop; };' > "$tree/$host"
  echo "#include \"$host\"" | tee "$tree/lib/drv/rootpages/rootpages.h" > "$tree/apps/one/other.c"
  printf 'c_library(name = "part", srcs = %s)\nc_library(name = "other", srcs = ["other.c"])\nc_shared(name = "file", deps = [":part"], symbol = "one", max_bytes = 1)\n' "$1" > "$tree/apps/one/BUCK"
  printf '#include "apps/one/part.h"\n' > "$tree/apps/one/part.c"
  printf '%s\n' "$2" > "$tree/apps/one/part.h"
}
application '["part.c"]' ''
shape check
says 0 "the file is current"
for sources in '["part.c"]' 'glob(["pa*.c"])'; do
  application "$sources" '#include "lib/drv/rootpages/rootpages.h"'
  shape check
  says 1 "host-only apps/one/part.c:1: a file of an application reads $host by apps/one/part.h -> lib/drv/rootpages/rootpages.h"
done
application 'files("part")' ''
shape check
says 2 "'srcs' must be a literal list"

# a tree without a boundary, and this repository
find "$tree" -mindepth 1 -delete
shape check
says 0 "no application is loaded from a file here"
bash "$shape" check "$root" > "$work/said" 2>&1 || bad "this repository: $(cat "$work/said")"
bash "$shape" list "$root" > "$work/list" || bad "this repository has no list"
for name in pageserve_file keybook_rule pageserve_ask pageserve_press keyserve_view keyserve_news blobs_wanted ev_head root_config signin_store signin_pace endpoints_state declare_table; do
  grep -qE "^(struct|union|alias) $name: " "$work/list" || bad "$name is not in the boundary of this repository"
done
grep -q '^values: .*ROOT_DRIVER_HTTPS' "$work/list" || bad "no enum of the drivers"
[ "$failed" = 0 ] || exit 1
echo "test_evshape: $((tried + 2)) passed, 0 failed"
