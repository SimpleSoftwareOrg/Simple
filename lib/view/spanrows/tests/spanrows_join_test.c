#include "ctest/ctest.h"
#include "lib/view/spanrows/tests/spanrows_kit.h"

enum { JOIN_RUN = 1000000, JOIN_FIRST = 1000 };

static void join_begin(void) {
    spanrows_kit_clear();
    (void)spanrows_kit_add(1, 0, 0, JOIN_RUN);
}

static void join_look(ctest_t *test, uint32_t count) {
    CHECK_EQ_U64(test, spanrows_kit_look(JOIN_RUN).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.count, count);
    CHECK_EQ_U64(test, spanrows_kit_rows.left_out, 0);
}

static void t_a_fault_is_never_joined_away(ctest_t *test) {
    join_begin();
    for (uint64_t key = 2; key <= 5000; key++) {
        spanrows_span *span = spanrows_kit_add(key, 1, key * 190, key * 190 + 100);
        if (key != 3000) continue;
        span->result = SPANROWS_FAULT;
        span->name = core_str_from_cstr("broken");
    }
    join_look(test, 3);
    CHECK_EQ_STR(test, spanrows_kit_lines(0, 3),
                 "0 1 0-1000000 1000000 8 1 step\n"
                 "1 2 380-950100 499800 24 4998 4998 short steps, 499 ms\n"
                 "1 3000 570000-570100 100 0 1 broken");
    CHECK_EQ_U64(test, spanrows_kit_rows.rows[1].result, SPANROWS_GOOD);
    CHECK_EQ_U64(test, spanrows_kit_rows.rows[2].result, SPANROWS_FAULT);
}

static void join_hundreds(uint64_t last) {
    join_begin();
    for (uint64_t key = 2; key <= last; key++) (void)spanrows_kit_add(key, 1, key * 10, key * 10 + 10000 - key % 2);
}

static void t_two_hundred_stand_and_one_more_joins(ctest_t *test) {
    join_hundreds(SPANROWS_ROWS_MAX);
    join_look(test, SPANROWS_ROWS_MAX);
    for (uint32_t index = 0; index < SPANROWS_ROWS_MAX; index++) CHECK_EQ_U64(test, spanrows_kit_rows.rows[index].spans, 1);
    CHECK_EQ_STR(test, spanrows_kit_row(2), "1 3 30-10029 9999 0 1 step");
    join_hundreds(SPANROWS_ROWS_MAX + 1);
    join_look(test, 102);
    CHECK_EQ_STR(test, spanrows_kit_lines(1, 2), "1 2 20-10020 10000 8 1 step\n1 3 30-12009 999900 16 100 100 short steps, 999 ms");
}

static void t_what_is_below_goes_along(ctest_t *test) {
    join_begin();
    for (uint64_t number = 0; number < 120; number++) {
        (void)spanrows_kit_add(JOIN_FIRST + number, 1, number, number + 10);
        (void)spanrows_kit_add(2 * JOIN_FIRST + number, JOIN_FIRST + number, number + 5, number + 8);
    }
    join_look(test, 2);
    CHECK_EQ_STR(test, spanrows_kit_row(1), "1 1000 0-129 1560 24 240 240 short steps, 1 ms");
}

static void t_a_fault_below_keeps_its_way(ctest_t *test) {
    join_begin();
    for (uint64_t number = 0; number < 210; number++) (void)spanrows_kit_add(JOIN_FIRST + number, 1, number, number + 10);
    spanrows_kit_add(5000, 1100, 103, 104)->result = SPANROWS_FAULT;
    (void)spanrows_kit_add(5001, 1100, 105, 106);
    join_look(test, 5);
    CHECK_EQ_STR(test, spanrows_kit_lines(1, 4),
                 "1 1000 0-219 2090 24 209 209 short steps, 2 ms\n1 1100 100-110 10 0 1 step\n2 5000 103-104 1 0 1 step\n2 5001 105-106 1 0 1 step");
}

static void join_three_hundred(uint64_t cause) {
    for (uint64_t number = 0; number < 300; number++) (void)spanrows_kit_add(JOIN_FIRST + number, cause, 100 + number, 110 + number);
}

static void t_one_short_step_keeps_its_name(ctest_t *test) {
    join_begin();
    (void)spanrows_kit_add(2, 0, 10, 500010);
    spanrows_kit_add(3, 2, 20, 30)->name = core_str_from_cstr("alone");
    join_three_hundred(1);
    join_look(test, 4);
    CHECK_EQ_STR(test, spanrows_kit_lines(1, 3),
                 "1 1000 100-409 3000 24 300 300 short steps, 3 ms\n0 2 10-500010 500000 0 1 step\n1 3 20-30 10 0 1 alone");
}

static void join_long_ones(void) {
    join_begin();
    for (uint64_t number = 0; number < 250; number++) {
        (void)spanrows_kit_add(JOIN_FIRST + number, 1, 3000 * number, 3000 * number + 20000 + (number == 200 ? 1 : 0));
    }
}

static void t_many_long_ones_are_joined_too(ctest_t *test) {
    join_long_ones();
    join_look(test, 3);
    CHECK_EQ_STR(test, spanrows_kit_lines(1, 2), "1 1000 0-767000 4980000 48 249 249 steps, 4.98 s\n1 1200 600000-620001 20001 8 1 step");
}

static void t_each_step_of_joining_begins_anew(ctest_t *test) {
    join_long_ones();
    (void)spanrows_kit_add(4000, 0, 500000, 500010);
    (void)spanrows_kit_add(4001, 0, 500001, 500011);
    join_look(test, 4);
    CHECK_EQ_STR(test, spanrows_kit_row(3), "0 4000 500000-500011 20 16 2 2 short steps, 20 \xC2\xB5s");
}

static void t_more_faults_than_rows_are_counted(ctest_t *test) {
    join_begin();
    for (uint64_t number = 0; number < 250; number++) spanrows_kit_add(JOIN_FIRST + number, 1, number, number + 10)->result = SPANROWS_FAULT;
    (void)spanrows_kit_add(5000, 1, 900, 901);
    CHECK_EQ_U64(test, spanrows_kit_look(0).status, SPANROWS_READY);
    CHECK_EQ_U64(test, spanrows_kit_rows.count, SPANROWS_ROWS_MAX);
    CHECK_EQ_U64(test, spanrows_kit_rows.left_out, 52);
    CHECK_EQ_U64(test, spanrows_kit_rows.faults_left_out, 51);
}

static void t_marks_of_joined_steps_stay(ctest_t *test) {
    join_begin();
    join_three_hundred(9);
    join_look(test, 2);
    CHECK_EQ_STR(test, spanrows_kit_row(1), "0 1000 100-409 3000 17 300 300 short steps, 3 ms");
    CHECK_EQ_U64(test, spanrows_kit_rows.rows[1].result, SPANROWS_GOOD);
    join_begin();
    join_three_hundred(1);
    spanrows_kit_add(5000, 1, JOIN_RUN - 10, 0)->result = SPANROWS_RUNNING;
    join_look(test, 2);
    CHECK_EQ_STR(test, spanrows_kit_row(1), "1 1000 100-1000000 3010 24 301 301 short steps, 3 ms");
    CHECK_EQ_U64(test, spanrows_kit_rows.rows[1].result, SPANROWS_RUNNING);
}

CTEST_SUITE("spanrows_join", {"a_fault_is_never_joined_away", t_a_fault_is_never_joined_away},
            {"two_hundred_stand_and_one_more_joins", t_two_hundred_stand_and_one_more_joins},
            {"what_is_below_goes_along", t_what_is_below_goes_along}, {"a_fault_below_keeps_its_way", t_a_fault_below_keeps_its_way},
            {"one_short_step_keeps_its_name", t_one_short_step_keeps_its_name},
            {"many_long_ones_are_joined_too", t_many_long_ones_are_joined_too},
            {"each_step_of_joining_begins_anew", t_each_step_of_joining_begins_anew},
            {"more_faults_than_rows_are_counted", t_more_faults_than_rows_are_counted},
            {"marks_of_joined_steps_stay", t_marks_of_joined_steps_stay})
