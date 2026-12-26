#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/src/evstep_internal.h"
#include "lib/rt/evstep/tests/bulk.h"

enum { ROOM = 5 * EVSTEP_PAGE_BYTES + 3, LISTS = 4, FIRST_WORD = 700, STEP_SEQ = 41, FLIP = 0x10, NEVER = INT32_MAX, PASSES = 4 };

typedef struct told {
    evstep_stretch rows[LISTS];
    uint32_t number;
    uint32_t asked;
    uint32_t most_asked;
} told;

static _Alignas(8) unsigned char room[ROOM];
static told answer;
static evstep_page few[KIT_PAGES];

static uint32_t tell(void *context, const unsigned char *bytes, uint32_t count, const evstep_stretch **found) {
    told *kept = context;
    (void)bytes;
    (void)count;
    kept->asked++;
    if (kept->asked > kept->most_asked) return 0;
    *found = kept->rows;
    return kept->number;
}

static uint64_t told_sum(uint32_t number, bool cached) {
    evstep_teller teller = {.zeros = tell, .context = &answer};
    evstep_tally tally = {.lifted = true, .teller = &teller};
    if (cached) tally.cache = (evstep_cache){.pages = few, .count = KIT_PAGES};
    answer.number = number;
    answer.asked = 0;
    return evstep_part_sum(&tally, room, ROOM, FIRST_WORD);
}

static void open_room(void) {
    memset(room, 0, sizeof room);
    memset(&answer, 0, sizeof answer);
    memset(few, 0, sizeof few);
    answer.most_asked = 1;
    for (uint32_t index = 0; index < ROOM; index += EVSTEP_PAGE_BYTES * 2u) room[index] = 7;
    room[ROOM - 1] = 9;
}

static void t_a_sum_without_zero_stretches_is_the_same(ctest_t *test) {
    uint64_t expected;
    open_room();
    expected = evstep_lifted_sum(room, ROOM, FIRST_WORD);
    CHECK_EQ_U64(test, told_sum(0, false), expected);
    answer.rows[0] = (evstep_stretch){.offset = 1, .bytes = 2 * EVSTEP_PAGE_BYTES - 1};
    answer.rows[1] = (evstep_stretch){.offset = 2 * EVSTEP_PAGE_BYTES + 8, .bytes = EVSTEP_PAGE_BYTES + 3};
    answer.rows[2] = (evstep_stretch){.offset = 4 * EVSTEP_PAGE_BYTES + 5, .bytes = 6};
    CHECK_EQ_U64(test, told_sum(3, false), expected);
    CHECK_EQ_U64(test, told_sum(3, true), expected);
    CHECK_EQ_U64(test, told_sum(3, true), expected);
    CHECK_EQ_U64(test, answer.asked, 2);
}

static void t_a_told_stretch_is_not_read(ctest_t *test) {
    uint64_t expected;
    open_room();
    expected = evstep_lifted_sum(room, ROOM, FIRST_WORD);
    answer.rows[0] = (evstep_stretch){.offset = 8, .bytes = 80};
    room[8] = 1;
    room[87] = 1;
    CHECK_EQ_U64(test, told_sum(1, false), expected);
    room[88] = 1;
    CHECK(test, told_sum(1, false) != expected);
    room[88] = 0;
    room[7] = 1;
    CHECK(test, told_sum(1, false) != expected);
}

static void t_a_word_partly_outside_a_stretch_is_read(ctest_t *test) {
    uint64_t expected;
    open_room();
    expected = evstep_lifted_sum(room, ROOM, FIRST_WORD);
    answer.rows[0] = (evstep_stretch){.offset = 9, .bytes = 80};
    room[8] = 1;
    CHECK(test, told_sum(1, false) != expected);
    room[8] = 0;
    room[89] = 1;
    CHECK(test, told_sum(1, false) != expected);
    room[89] = 0;
    CHECK_EQ_U64(test, told_sum(1, false), expected);
}

static void t_a_stretch_that_does_not_fit_is_read(ctest_t *test) {
    const evstep_stretch wrong[] = {{ROOM + 1, 8}, {ROOM - 8, 16}, {NEVER, NEVER}, {8, NEVER}, {16, 0}, {17, 7}};
    uint64_t expected;
    open_room();
    memset(room, 5, sizeof room);
    expected = evstep_lifted_sum(room, ROOM, FIRST_WORD);
    for (uint32_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        answer.rows[0] = wrong[index];
        CHECK_EQ_U64(test, told_sum(1, false), expected);
        CHECK_EQ_U64(test, answer.asked, 1);
    }
}

static void t_a_list_out_of_order_ends_and_reads_no_byte_twice(ctest_t *test) {
    uint64_t expected;
    open_room();
    expected = evstep_lifted_sum(room, ROOM, FIRST_WORD);
    answer.rows[0] = (evstep_stretch){.offset = 3 * EVSTEP_PAGE_BYTES, .bytes = EVSTEP_PAGE_BYTES};
    answer.rows[1] = (evstep_stretch){.offset = EVSTEP_PAGE_BYTES, .bytes = EVSTEP_PAGE_BYTES};
    answer.rows[2] = answer.rows[0];
    CHECK_EQ_U64(test, told_sum(3, false), expected);
}

static void t_a_full_list_is_asked_for_again(ctest_t *test) {
    uint64_t expected;
    open_room();
    expected = evstep_lifted_sum(room, ROOM, FIRST_WORD);
    answer.most_asked = 2;
    answer.rows[0] = (evstep_stretch){.offset = EVSTEP_PAGE_BYTES, .bytes = EVSTEP_PAGE_BYTES};
    CHECK_EQ_U64(test, told_sum(1, false), expected);
    CHECK_EQ_U64(test, answer.asked, 3);
}

static uint32_t tell_state(void *context, const unsigned char *bytes, uint32_t count, const evstep_stretch **found) {
    static evstep_stretch zeros;
    uint32_t *asked = context;
    uint32_t last = count;
    if (bytes == bulk_small.states[BULK_FAR_STATE].bytes) (*asked)++;
    while (last > 0 && bytes[last - 1u] == 0) last--;
    zeros = (evstep_stretch){.offset = last, .bytes = count - last};
    *found = &zeros;
    return 1;
}

static evstep_rc run_told(lab_kit *kit, const evstep_teller *teller) {
    evstep_told told = {.engine = kit->engine, .teller = *teller};
    return evstep_run_told(&told, &kit->input, &kit->area, &kit->result);
}

static void t_the_guard_asks_before_and_after_a_call(ctest_t *test) {
    lab_kit *kit = bulk_open(&bulk_small);
    bulk_write write = {.state = BULK_FAR_STATE, .offset = 0, .mask = FLIP};
    uint32_t asked = 0;
    evstep_teller teller = {.zeros = tell_state, .context = &asked};
    CHECK_EQ_U64(test, kit->built, EVPLAN_OK);
    for (uint32_t index = BULK_PAGE; index < bulk_small.states[BULK_FAR_STATE].count; index++) {
        write.offset = index;
        bulk_prepare(kit, STEP_SEQ);
        bulk_arm(index % 2u == 0 ? BULK_BY_HANDLER : BULK_BY_FOLD, &write);
        CHECK(test, bulk_refused_by(kit, run_told(kit, &teller), index % 2u == 0 ? BULK_HAND_INSTANCE : BULK_KEEP_INSTANCE));
    }
    bulk_prepare(kit, STEP_SEQ);
    asked = 0;
    CHECK_EQ_U64(test, run_told(kit, &teller), EVSTEP_DONE);
    CHECK_EQ_U64(test, asked, PASSES);
}

static void t_nobody_to_ask_is_no_help_and_no_engine_is_an_argument(ctest_t *test) {
    lab_kit *kit = bulk_open(&bulk_small);
    evstep_teller nobody = {.zeros = NULL, .context = NULL};
    evstep_call_args call = {.system = 0};
    CHECK_EQ_U64(test, kit->built, EVPLAN_OK);
    bulk_prepare(kit, STEP_SEQ);
    CHECK_EQ_U64(test, run_told(kit, &nobody), EVSTEP_DONE);
    CHECK_EQ_U64(test, evstep_run_told(NULL, &kit->input, &kit->area, &kit->result), EVSTEP_ARG);
    CHECK_EQ_U64(test, evstep_call_told(NULL, &call, &kit->area, &kit->result), EVSTEP_ARG);
}

CTEST_SUITE("evstep_zeros", {"a_sum_without_zero_stretches_is_the_same", t_a_sum_without_zero_stretches_is_the_same},
            {"a_told_stretch_is_not_read", t_a_told_stretch_is_not_read},
            {"a_word_partly_outside_a_stretch_is_read", t_a_word_partly_outside_a_stretch_is_read},
            {"a_stretch_that_does_not_fit_is_read", t_a_stretch_that_does_not_fit_is_read},
            {"a_list_out_of_order_ends_and_reads_no_byte_twice",
             t_a_list_out_of_order_ends_and_reads_no_byte_twice},
            {"a_full_list_is_asked_for_again", t_a_full_list_is_asked_for_again},
            {"the_guard_asks_before_and_after_a_call", t_the_guard_asks_before_and_after_a_call},
            {"nobody_to_ask_is_no_help_and_no_engine_is_an_argument",
             t_nobody_to_ask_is_no_help_and_no_engine_is_an_argument})
