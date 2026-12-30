#include "ctest/ctest.h"
#include "lib/io/reqtime/tests/reqtime_kit.h"

static const timerow *one_row(void) {
    return reqtime_kit_times.store.held == 1 ? &reqtime_kit_times.store.rows[0] : NULL;
}

static void t_a_turn_of_100_ms_leaves_no_row_and_one_longer_does(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_turn_begin(&reqtime_kit_times);
    reqtime_kit_pass(REQTIME_SLOW_TURN_US);
    reqtime_turn_part(&reqtime_kit_times, 0);
    reqtime_turn_end(&reqtime_kit_times, core_str_from_cstr("run"));
    CHECK(test, one_row() == NULL);
    reqtime_kit_row();
    CHECK(test, one_row() != NULL && one_row()->kind == TIMEROW_TURN && one_row()->whole_us == REQTIME_SLOW_TURN_US + 1);
    CHECK(test, reqtime_kit_end());
}

static void wait_micros(uint32_t micros) {
    reqtime_waiting(reqtime_kit_line);
    reqtime_kit_pass(micros);
    reqtime_waited(reqtime_kit_line);
}

static void t_a_slow_turn_knows_its_longest_part_and_divides_its_time(ctest_t *test) {
    reqtime_class was;
    const timerow *row;
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_turn_begin(&reqtime_kit_times);
    reqtime_kit_pass(1000);
    reqtime_turn_part(&reqtime_kit_times, 3);
    was = reqtime_enter(&reqtime_kit_times.book, REQTIME_OUTSIDE);
    reqtime_kit_pass(300000);
    reqtime_leave(&reqtime_kit_times.book, was);
    reqtime_turn_part(&reqtime_kit_times, 4);
    wait_micros(900000);
    reqtime_kit_pass(2000);
    reqtime_turn_part(&reqtime_kit_times, 5);
    CHECK_EQ_U64(test, reqtime_kit_times.turn.longest, 4);
    reqtime_turn_end(&reqtime_kit_times, core_str_from_cstr("https"));
    row = one_row();
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_MEM(test, row->name, row->name_bytes, "https", 5);
    CHECK_EQ_U64(test, row->longest_us, 300000);
    CHECK_EQ_U64(test, row->own_us, 3000);
    CHECK_EQ_U64(test, row->outside_us, 300000);
    CHECK_EQ_U64(test, row->still_us, 900000);
    CHECK_EQ_U64(test, row->whole_us, 1203000);
    CHECK(test, reqtime_kit_end());
}

static void t_a_turn_that_only_waits_leaves_no_row(ctest_t *test) {
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    reqtime_turn_begin(&reqtime_kit_times);
    wait_micros(1000000);
    reqtime_turn_part(&reqtime_kit_times, 0);
    reqtime_turn_end(&reqtime_kit_times, core_str_from_cstr("run"));
    CHECK(test, one_row() == NULL);
    CHECK(test, reqtime_kit_end());
}

static void t_a_configuration_without_a_clock_or_a_folder_is_refused(ctest_t *test) {
    static reqtime times;
    reqtime_config config = {.limits = {.day_bytes = 1, .folder_bytes = 1}};
    CHECK(test, !reqtime_init(&times, &config));
    CHECK(test, reqtime_kit_start(TIMEROW_CALL));
    config.clock = reqtime_kit_times.book.clock;
    CHECK(test, !reqtime_init(&times, &config));
    config.files = &reqtime_kit_folder;
    CHECK(test, reqtime_init(&times, &config));
    CHECK(test, reqtime_kit_end());
}

CTEST_SUITE("reqtime_turn",
            {"a_turn_of_100_ms_leaves_no_row_and_one_longer_does", t_a_turn_of_100_ms_leaves_no_row_and_one_longer_does},
            {"a_slow_turn_knows_its_longest_part_and_divides_its_time", t_a_slow_turn_knows_its_longest_part_and_divides_its_time},
            {"a_turn_that_only_waits_leaves_no_row", t_a_turn_that_only_waits_leaves_no_row},
            {"a_configuration_without_a_clock_or_a_folder_is_refused", t_a_configuration_without_a_clock_or_a_folder_is_refused})
