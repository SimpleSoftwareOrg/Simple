#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/textdiff/tests/textdiff_kit.h"
#include "lib/fmt/textdiff/textdiff.h"
#include "lib/sim/simrng/simrng.h"

enum { SEED = 1128, PAIRS = 5000, LINES = 15, SPELLINGS = 6, AROUND = 5, ROOM = 4096 };

static char g_rooms[4][ROOM];

static core_str_t make_text(simrng_t *random, char *room, uint64_t spellings) {
    static const char *const lines[SPELLINGS] = {"a\n", "b\n", "c\n", "\n", "}\n", "_d\n"};
    uint64_t count = simrng_below(random, LINES);
    core_buf_t into;
    (void)core_buf_init(&into, room, ROOM);
    for (uint64_t index = 0; index < count; index++) {
        core_buf_put_str(&into, core_str_from_cstr(lines[simrng_below(random, spellings)]));
    }
    if (simrng_below(random, 3) == 0) core_buf_put_char(&into, 'a');
    return core_buf_str(&into);
}

static void check_pair(ctest_t *test, const textdiff_ask *ask) {
    core_buf_t patch;
    core_buf_t applied;
    textdiff_counts counts;
    (void)core_buf_init(&patch, g_rooms[2], ROOM);
    (void)core_buf_init(&applied, g_rooms[3], ROOM);
    CHECK_EQ_U64(test, textdiff_kit_write(ask, &patch), core_str_eq(ask->old_text, ask->new_text) ? TEXTDIFF_SAME : TEXTDIFF_CHANGED);
    counts = textdiff_kit_counts();
    CHECK(test, textdiff_kit_apply(ask->old_text, core_buf_str(&patch), &applied));
    CHECK_EQ_MEM(test, g_rooms[3], core_buf_len(&applied), ask->new_text.ptr, ask->new_text.len);
    CHECK_EQ_U64(test, counts.added, textdiff_kit_marked().added);
    CHECK_EQ_U64(test, counts.removed, textdiff_kit_marked().removed);
    CHECK_EQ_U64(test, counts.added + counts.removed, textdiff_kit_smallest(ask->old_text, ask->new_text));
}

static void t_the_patch_gives_the_new_text(ctest_t *test) {
    simrng_t random;
    simrng_seed(&random, SEED);
    for (uint32_t pair = 0; pair < PAIRS; pair++) {
        uint64_t spellings = 1u + simrng_below(&random, SPELLINGS);
        core_str_t old_text = make_text(&random, g_rooms[0], spellings);
        core_str_t new_text = make_text(&random, g_rooms[1], spellings);
        textdiff_ask ask = textdiff_kit_ask(old_text, new_text);
        ask.around = simrng_below(&random, AROUND) & UINT32_MAX;
        check_pair(test, &ask);
    }
}

CTEST_SUITE("textdiff_random", {"the_patch_gives_the_new_text", t_the_patch_gives_the_new_text})
