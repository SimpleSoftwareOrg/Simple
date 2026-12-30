#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/costbook/tests/costbook_kit.h"

enum { FIRST = 1000, KINDS = 20000, BESIDE_THE_CLASS = 7 };

static uint32_t fill(uint32_t kinds) {
    uint32_t pushed_out = 0;
    for (uint32_t index = 0; index < kinds; index++) pushed_out += kit_add_used(FIRST + index, costbook_kit_run(index)) ? 1u : 0u;
    return pushed_out;
}

static costbook_from from_of(uint32_t index) {
    return costbook_kit_ask_kind(FIRST + index).source.of[COSTBOOK_RUN];
}

static void t_a_full_table_drops_the_longest_unused_of_8(ctest_t *test) {
    costbook_kit_begin(8);
    CHECK_EQ_U64(test, fill(BESIDE_THE_CLASS), 0);
    CHECK(test, !kit_add_used(FIRST, costbook_kit_run(0)));
    CHECK(test, kit_add_used(FIRST + BESIDE_THE_CLASS, costbook_kit_run(50)));
    CHECK_EQ_U64(test, from_of(1), COSTBOOK_FROM_CLASS);
    for (uint32_t index = 0; index <= BESIDE_THE_CLASS; index++) {
        if (index != 1) CHECK_EQ_U64(test, from_of(index), COSTBOOK_FROM_KIND);
    }
    CHECK_EQ_U64(test, costbook_kit_ask_kind(FIRST + BESIDE_THE_CLASS).value.run_ms, 50);
    CHECK_EQ_U64(test, kit_used_rows(), 8);
    CHECK(test, kit_outside_untouched());
}

static void t_a_new_row_keeps_nothing_of_the_old_one(ctest_t *test) {
    costbook_kit_begin(1);
    (void)kit_add_used(FIRST, costbook_kit_memory(900));
    CHECK(test, kit_add_used(FIRST + 1, costbook_kit_run(5)));
    CHECK_EQ_U64(test, costbook_kit_ask_kind(FIRST + 1).value.memory_kib, DEMAND_UNKNOWN);
}

static void t_a_table_of_one_row_holds_the_last_kind(ctest_t *test) {
    costbook_kit_begin(1);
    CHECK_EQ_U64(test, fill(3), 3);
    CHECK_EQ_U64(test, from_of(2), COSTBOOK_FROM_KIND);
    CHECK_EQ_U64(test, from_of(1), COSTBOOK_FROM_NOTHING);
    CHECK(test, kit_outside_untouched());
}

static void t_a_large_table_stays_inside_its_rows(ctest_t *test) {
    uint32_t pushed_out;
    costbook_kit_begin(KIT_CAPACITY);
    pushed_out = fill(KINDS);
    CHECK_EQ_U64(test, kit_used_rows() + pushed_out, KINDS + 1);
    CHECK(test, kit_used_rows() > KIT_CAPACITY - KIT_CAPACITY / 8);
    CHECK_EQ_U64(test, from_of(KINDS - 1), COSTBOOK_FROM_KIND);
    CHECK_EQ_U64(test, from_of(0), COSTBOOK_FROM_CLASS);
    CHECK(test, kit_outside_untouched());
}

static void t_a_table_without_rows_learns_nothing(ctest_t *test) {
    costbook_kit_begin(0);
    CHECK_EQ_U64(test, fill(2), 0);
    CHECK_EQ_U64(test, from_of(0), COSTBOOK_FROM_NOTHING);
    CHECK(test, kit_outside_untouched());
}

CTEST_SUITE("costbook_table",
            {"a_full_table_drops_the_longest_unused_of_8", t_a_full_table_drops_the_longest_unused_of_8},
            {"a_new_row_keeps_nothing_of_the_old_one", t_a_new_row_keeps_nothing_of_the_old_one},
            {"a_table_of_one_row_holds_the_last_kind", t_a_table_of_one_row_holds_the_last_kind},
            {"a_large_table_stays_inside_its_rows", t_a_large_table_stays_inside_its_rows},
            {"a_table_without_rows_learns_nothing", t_a_table_without_rows_learns_nothing})
