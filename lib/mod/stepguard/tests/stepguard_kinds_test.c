#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/stepguard/tests/guardbench.h"

static void check_named(ctest_t *test, uint16_t ask, uint16_t reason, uint16_t emit_kind) {
    CHECK_EQ_U64(test, guardbench_told.last_many.kind, (uint64_t)GUARDBENCH_ASK + ask);
    CHECK_EQ_U64(test, guardbench_told.last_many.module, GUARDBENCH_REFUSER);
    CHECK_EQ_U64(test, guardbench_told.last_many.reason, reason);
    CHECK_EQ_U64(test, guardbench_told.last_many.emit_kind, emit_kind);
}

static void t_the_most_refused_kinds_are_named(ctest_t *test) {
    CHECK(test, guardbench_open(7) && guardbench_start());
    CHECK(test, guardbench_refuse_often(4, 2) && guardbench_refuse_often(2, 3) && guardbench_refuse(0, GUARDBENCH_UNRESERVED));
    CHECK(test, guardbench_refuse(7, GUARDBENCH_UNRESERVED) && guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    check_named(test, 2, EV_REFUSED_UNDECLARED_EMIT, GUARDBENCH_WAKE);
    CHECK_EQ_U64(test, guardbench_told.last_many.count, 7);
    CHECK_EQ_U64(test, guardbench_told.last_many.of_kind, 3);
    CHECK_EQ_U64(test, guardbench_row(4)->total, 2);
    CHECK_EQ_U64(test, guardbench_row(2)->total, 3);
    CHECK_EQ_U64(test, guardbench_row(0)->total, 1);
    CHECK_EQ_U64(test, guardbench_row(7)->total, 1);
    CHECK_EQ_U64(test, guardbench_row(7)->reason, EV_REFUSED_COMMIT_WITHOUT_RESERVE);
    CHECK_EQ_U64(test, guardbench_row(1)->total, 0);
}

static void t_a_kind_shows_its_latest_reason(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(3, 2) && guardbench_refuse(3, GUARDBENCH_UNRESERVED));
    CHECK(test, guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    check_named(test, 3, EV_REFUSED_COMMIT_WITHOUT_RESERVE, EV_NO_KIND);
    CHECK_EQ_U64(test, guardbench_row(3)->total, 3);
}

static void t_a_report_names_a_kind_of_now_and_not_of_an_older_time(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(5, 6) && guardbench_minutes(12));
    CHECK_EQ_U64(test, guardbench_told.quiet, 1);
    CHECK(test, guardbench_refuse_often(6, 3) && guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.many, 2);
    check_named(test, 6, EV_REFUSED_UNDECLARED_EMIT, GUARDBENCH_WAKE);
    CHECK_EQ_U64(test, guardbench_row(5)->total, 6);
}

static bool refuse_then_wait(uint16_t ask, uint32_t minutes) {
    return guardbench_refuse_often(ask, 1) && guardbench_minutes(minutes);
}

static void t_the_named_kind_was_refused_in_the_ten_minutes_of_the_report(ctest_t *test) {
    int64_t first_us;
    CHECK(test, guardbench_begin() && refuse_then_wait(0, 7) && refuse_then_wait(0, 9));
    first_us = guardbench_now_us;
    CHECK(test, refuse_then_wait(1, 2) && refuse_then_wait(1, 1));
    CHECK_EQ_U64(test, guardbench_told.many, 0);
    CHECK(test, refuse_then_wait(2, 1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK_EQ_U64(test, guardbench_told.last_many.count, 3);
    CHECK_EQ_I64(test, guardbench_told.last_many.since_us, first_us);
    check_named(test, 1, EV_REFUSED_UNDECLARED_EMIT, GUARDBENCH_WAKE);
}

static void t_kinds_that_join_an_open_slot_are_counted_apart(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(0, 1) && guardbench_seconds(1));
    CHECK(test, guardbench_refuse_often(1, 2) && guardbench_seconds(1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    check_named(test, 1, EV_REFUSED_UNDECLARED_EMIT, GUARDBENCH_WAKE);
    CHECK_EQ_U64(test, guardbench_recent(0), 1);
}

static void t_three_kinds_refused_once_each_are_not_told_as_three_of_one(ctest_t *test) {
    CHECK(test, guardbench_begin() && refuse_then_wait(5, 12));
    CHECK(test, refuse_then_wait(5, 1) && refuse_then_wait(1, 1) && refuse_then_wait(2, 1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    CHECK_EQ_U64(test, guardbench_told.last_many.count, 3);
    CHECK_EQ_U64(test, guardbench_told.last_many.of_kind, 1);
    check_named(test, 5, EV_REFUSED_UNDECLARED_EMIT, GUARDBENCH_WAKE);
}

static void t_of_equal_kinds_the_first_row_is_named(ctest_t *test) {
    CHECK(test, guardbench_begin() && guardbench_refuse_often(2, 2) && guardbench_refuse_often(0, 2) && guardbench_minutes(1));
    CHECK_EQ_U64(test, guardbench_told.many, 1);
    check_named(test, 2, EV_REFUSED_UNDECLARED_EMIT, GUARDBENCH_WAKE);
}

static void t_a_ninth_kind_takes_the_place_of_the_least_refused(ctest_t *test) {
    CHECK(test, guardbench_begin());
    for (uint16_t ask = 0; ask < STEPGUARD_KINDS; ask++) CHECK(test, guardbench_refuse_often(ask, ask == 6 ? 1 : 3));
    CHECK(test, guardbench_minutes(1) && guardbench_refuse_often(6, 1));
    CHECK_EQ_U64(test, guardbench_recent(6), 2);
    CHECK(test, guardbench_refuse_often(8, 2));
    CHECK_EQ_U64(test, guardbench_row(6)->total, 0);
    CHECK_EQ_U64(test, guardbench_row(8)->total, 4);
    CHECK_EQ_U64(test, guardbench_row(8)->borrowed, 2);
    CHECK_EQ_U64(test, guardbench_recent(8), 2);
    for (uint16_t ask = 0; ask < 6; ask++) CHECK_EQ_U64(test, guardbench_row(ask)->total, 3);
    CHECK_EQ_U64(test, guardbench_row(7)->total, 3);
}

static void check_nothing_is_left_in(ctest_t *test, uint32_t slot) {
    CHECK(test, guardbench_begin());
    for (uint16_t ask = 0; ask < STEPGUARD_KINDS; ask++) CHECK(test, guardbench_refuse_often(ask, ask == 6 ? 1 : 3));
    CHECK(test, guardbench_minutes(1));
    for (uint32_t minute = 0; minute < slot; minute++) CHECK(test, refuse_then_wait(0, 1));
    CHECK_EQ_U64(test, guardbench_counts()->slots[slot].by_row[6], 1);
    CHECK(test, guardbench_refuse_often(8, 1));
    CHECK_EQ_U64(test, guardbench_row(8)->borrowed, 1);
    CHECK_EQ_U64(test, guardbench_recent(8), 1);
}

static void t_a_ninth_kind_begins_at_0_in_every_slot(ctest_t *test) {
    for (uint32_t slot = 0; slot < STEPGUARD_SLOTS; slot++) check_nothing_is_left_in(test, slot);
}

CTEST_SUITE("stepguard_kinds",
            {"the_most_refused_kinds_are_named", t_the_most_refused_kinds_are_named},
            {"a_kind_shows_its_latest_reason", t_a_kind_shows_its_latest_reason},
            {"a_report_names_a_kind_of_now_and_not_of_an_older_time", t_a_report_names_a_kind_of_now_and_not_of_an_older_time},
            {"the_named_kind_was_refused_in_the_ten_minutes_of_the_report",
             t_the_named_kind_was_refused_in_the_ten_minutes_of_the_report},
            {"kinds_that_join_an_open_slot_are_counted_apart", t_kinds_that_join_an_open_slot_are_counted_apart},
            {"three_kinds_refused_once_each_are_not_told_as_three_of_one",
             t_three_kinds_refused_once_each_are_not_told_as_three_of_one},
            {"of_equal_kinds_the_first_row_is_named", t_of_equal_kinds_the_first_row_is_named},
            {"a_ninth_kind_takes_the_place_of_the_least_refused", t_a_ninth_kind_takes_the_place_of_the_least_refused},
            {"a_ninth_kind_begins_at_0_in_every_slot", t_a_ninth_kind_begins_at_0_in_every_slot})
