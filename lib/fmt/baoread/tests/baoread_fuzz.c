#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/baoread/baoread.h"
#include "lib/fmt/jdom/jdom.h"

enum { INPUT_MOST = 16384, WISHES = 4, CUT_MOST = 32, ARENA_BYTES = 1048576 };

static baoread whole;
static baoread cut;
static _Alignas(16) unsigned char arena_bytes[ARENA_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static baoread_rc read_cut(baoread *reader, baoread_want want, core_str_t body, size_t step) {
    bool good = true;
    require(baoread_start(reader, want));
    for (size_t at = 0; good && at < body.len; at += step) {
        size_t len = body.len - at < step ? body.len - at : step;
        good = baoread_feed(reader, (core_str_t){body.ptr + at, len});
    }
    return baoread_end(reader);
}

static const json_value_t *inside(const json_value_t *from, const char *key) {
    return from == NULL ? NULL : json_obj_get(from, core_str_from_cstr(key));
}

static void hold_against_jdom(core_str_t body) {
    core_arena_t arena;
    json_limits_t limits = json_limits_default();
    const json_value_t *root = NULL;
    core_str_t expected;
    require(core_arena_init(&arena, arena_bytes, sizeof arena_bytes));
    limits.max_depth = BAOREAD_DEPTH;
    if (json_parse(&arena, body, &limits, (json_output_t){&root, NULL}) != JSON_OK) return;
    require(json_get_str(inside(inside(inside(root, "data"), "data"), "value"), &expected));
    require(core_str_eq(expected, baoread_text(&whole)));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 2 || size > INPUT_MOST) return 0;
    baoread_want want = (baoread_want)(1u + data[0] % WISHES);
    size_t step = 1u + data[1] % CUT_MOST;
    core_str_t body = {(const char *)data + 2, size - 2};
    baoread_rc first = read_cut(&whole, want, body, INPUT_MOST);
    baoread_rc second = read_cut(&cut, want, body, step);
    require(first == second && first >= BAOREAD_OK && first <= BAOREAD_BAD);
    require(core_str_eq(baoread_text(&whole), baoread_text(&cut)));
    require(baoread_number(&whole) == baoread_number(&cut) && baoread_locked(&whole) == baoread_locked(&cut));
    require(first == BAOREAD_OK || (baoread_text(&whole).ptr == NULL && baoread_locked(&whole)));
    if (want == BAOREAD_VALUE && first == BAOREAD_OK) hold_against_jdom(body);
    return 0;
}
