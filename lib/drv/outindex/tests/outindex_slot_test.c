#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/outindex/tests/outindex_kit.h"

enum { NUMBER = 15, OTHER = 0 };

static outindex_slot slots[OUTINDEX_SLOTS];

static outindex_slot made_slot(uint64_t which) {
    return (outindex_slot){.project = UINT64_MAX - which,
                           .engine = outkit_digest(which),
                           .tree = outkit_digest(which + 50u),
                           .modes = UINT32_MAX - 1u,
                           .trust_group = 7,
                           .used_s = 1785600000u + which};
}

static bool same(const outindex_slot *left, const outindex_slot *right) {
    if (left->project != right->project || left->modes != right->modes || left->trust_group != right->trust_group) return false;
    if (left->used_s != right->used_s || memcmp(&left->engine, &right->engine, sizeof left->engine) != 0) return false;
    return memcmp(&left->tree, &right->tree, sizeof left->tree) == 0;
}

static void setup(ctest_t *test) {
    outkit_reset();
    CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
    CHECK_EQ_I64(test, outkit_open(1), OUTINDEX_OK);
}

static outindex_rc take(size_t process, uint32_t number, outindex_slot *slot) {
    return outindex_slot_take(outkit_index(process), number, slot);
}

static void t_all_slots_begin_free_and_empty(ctest_t *test) {
    const outindex_slot empty = {0};
    setup(test);
    CHECK_EQ_I64(test, outindex_slots(outkit_index(0), slots), OUTINDEX_OK);
    for (uint32_t number = 0; number < OUTINDEX_SLOTS; number++) CHECK(test, same(&slots[number], &empty) && !slots[number].busy);
    CHECK_EQ_I64(test, take(1, NUMBER, &slots[0]), OUTINDEX_OK);
    CHECK(test, same(&slots[0], &empty) && !slots[0].busy);
}

static void t_the_next_one_reads_what_the_last_one_wrote(ctest_t *test) {
    const outindex_slot first = made_slot(1);
    const outindex_slot second = made_slot(2);
    outindex_slot found;
    setup(test);
    CHECK_EQ_I64(test, take(0, NUMBER, &found), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_slot_write(outkit_index(0), &first), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_slot_write(outkit_index(0), &second), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_slot_leave(outkit_index(0)), OUTINDEX_OK);
    CHECK_EQ_I64(test, take(1, NUMBER, &found), OUTINDEX_OK);
    CHECK(test, same(&found, &second));
    CHECK_EQ_I64(test, outindex_slot_leave(outkit_index(1)), OUTINDEX_OK);
    CHECK_EQ_I64(test, take(1, OTHER, &found), OUTINDEX_OK);
    CHECK(test, found.project == 0u);
}

static void t_a_taken_slot_is_busy_for_everybody(ctest_t *test) {
    outindex_slot found;
    setup(test);
    CHECK_EQ_I64(test, take(0, NUMBER, &found), OUTINDEX_OK);
    const uint64_t before = outkit_now();
    CHECK_EQ_I64(test, take(1, NUMBER, &found), OUTINDEX_TAKEN);
    CHECK(test, outkit_now() - before < OUTINDEX_WAIT_MS);
    for (size_t process = 0; process < 2u; process++) {
        CHECK_EQ_I64(test, outindex_slots(outkit_index(process), slots), OUTINDEX_OK);
        for (uint32_t number = 0; number < OUTINDEX_SLOTS; number++) CHECK(test, slots[number].busy == (number == NUMBER));
    }
    CHECK_EQ_I64(test, take(1, OTHER, &found), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_slot_leave(outkit_index(0)), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_slots(outkit_index(1), slots), OUTINDEX_OK);
    CHECK(test, !slots[NUMBER].busy && slots[OTHER].busy);
}

static void t_a_slot_of_a_dead_or_closed_process_is_free(ctest_t *test) {
    outindex_slot found;
    setup(test);
    CHECK_EQ_I64(test, take(0, NUMBER, &found), OUTINDEX_OK);
    outkit_die(0);
    CHECK_EQ_I64(test, take(1, NUMBER, &found), OUTINDEX_OK);
    outindex_close(outkit_index(1));
    CHECK_EQ_I64(test, outkit_open(0), OUTINDEX_OK);
    CHECK_EQ_I64(test, take(0, NUMBER, &found), OUTINDEX_OK);
}

static void t_only_the_holder_writes_and_holds_one(ctest_t *test) {
    const outindex_slot made = made_slot(1);
    outindex_slot found;
    setup(test);
    CHECK_EQ_I64(test, outindex_slot_write(outkit_index(0), &made), OUTINDEX_ARGUMENT);
    CHECK_EQ_I64(test, outindex_slot_leave(outkit_index(0)), OUTINDEX_ARGUMENT);
    CHECK_EQ_I64(test, take(0, OUTINDEX_SLOTS, &found), OUTINDEX_ARGUMENT);
    CHECK_EQ_I64(test, take(0, NUMBER, &found), OUTINDEX_OK);
    CHECK_EQ_I64(test, take(0, OTHER, &found), OUTINDEX_ARGUMENT);
    CHECK_EQ_I64(test, outindex_slot_leave(outkit_index(0)), OUTINDEX_OK);
    CHECK_EQ_I64(test, outindex_slot_write(outkit_index(0), &made), OUTINDEX_ARGUMENT);
}

static void t_a_busy_file_gives_no_slot(ctest_t *test) {
    outindex_slot found;
    setup(test);
    CHECK_EQ_I64(test, outindex_hold(outkit_index(0)), OUTINDEX_OK);
    CHECK_EQ_I64(test, take(1, NUMBER, &found), OUTINDEX_BUSY);
    CHECK_EQ_I64(test, outindex_slots(outkit_index(1), slots), OUTINDEX_BUSY);
    CHECK_EQ_I64(test, take(0, NUMBER, &found), OUTINDEX_OK);
}

CTEST_SUITE("outindex_slot", {"all_slots_begin_free_and_empty", t_all_slots_begin_free_and_empty},
            {"the_next_one_reads_what_the_last_one_wrote", t_the_next_one_reads_what_the_last_one_wrote},
            {"a_taken_slot_is_busy_for_everybody", t_a_taken_slot_is_busy_for_everybody},
            {"a_slot_of_a_dead_or_closed_process_is_free", t_a_slot_of_a_dead_or_closed_process_is_free},
            {"only_the_holder_writes_and_holds_one", t_only_the_holder_writes_and_holds_one},
            {"a_busy_file_gives_no_slot", t_a_busy_file_gives_no_slot})
