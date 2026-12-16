#include "ctest/ctest.h"
#include "tools/parity/new/parity_new.h"
#include "tools/parity/new/tests/tillfake.h"

enum { FIRST_STEP = 1, SECOND_STEP = 2, THIRD_STEP = 3 };

static const char incomplete[] = "the list of completed receipts is incomplete";

static void check_kept(ctest_t *test) {
    CHECK(test, tillfake_cut_between_equal_times());
    CHECK_EQ_U64(test, tillfake_stored(), TILLFAKE_RECEIPTS);
    CHECK_EQ_U64(test, tillfake_stored_once(), TILLFAKE_RECEIPTS);
    CHECK_EQ_U64(test, tillfake_longest_repeat(), 0);
    CHECK(test, !tillfake_ended_with(incomplete));
}

static void crash_at(ctest_t *test, tillfake_crash crash, uint32_t steps) {
    CHECK_EQ_I64(test, tillfake_run(crash, steps), PARITY_NEW_OK);
    CHECK_EQ_U64(test, tillfake_crashes(), 1);
    check_kept(test);
}

static void t_every_receipt_past_the_limit_is_kept_once(ctest_t *test) {
    CHECK_EQ_I64(test, tillfake_run(TILLFAKE_NO_CRASH, 0), PARITY_NEW_OK);
    CHECK_EQ_U64(test, tillfake_crashes(), 0);
    CHECK(test, tillfake_said(incomplete));
    check_kept(test);
}

static void t_a_crash_at_the_cut_first_write(ctest_t *test) { crash_at(test, TILLFAKE_AT_THE_CUT, FIRST_STEP); }
static void t_a_crash_at_the_cut_second_write(ctest_t *test) { crash_at(test, TILLFAKE_AT_THE_CUT, SECOND_STEP); }
static void t_a_crash_at_the_cut_third_write(ctest_t *test) { crash_at(test, TILLFAKE_AT_THE_CUT, THIRD_STEP); }
static void t_a_crash_at_the_next_pull_first_write(ctest_t *test) { crash_at(test, TILLFAKE_AT_THE_NEXT_PULL, FIRST_STEP); }
static void t_a_crash_at_the_next_pull_second_write(ctest_t *test) { crash_at(test, TILLFAKE_AT_THE_NEXT_PULL, SECOND_STEP); }
static void t_a_crash_at_the_next_pull_third_write(ctest_t *test) { crash_at(test, TILLFAKE_AT_THE_NEXT_PULL, THIRD_STEP); }

CTEST_SUITE("new_icash_till",
            {"every_receipt_past_the_limit_is_kept_once", t_every_receipt_past_the_limit_is_kept_once},
            {"a_crash_at_the_cut_first_write", t_a_crash_at_the_cut_first_write},
            {"a_crash_at_the_cut_second_write", t_a_crash_at_the_cut_second_write},
            {"a_crash_at_the_cut_third_write", t_a_crash_at_the_cut_third_write},
            {"a_crash_at_the_next_pull_first_write", t_a_crash_at_the_next_pull_first_write},
            {"a_crash_at_the_next_pull_second_write", t_a_crash_at_the_next_pull_second_write},
            {"a_crash_at_the_next_pull_third_write", t_a_crash_at_the_next_pull_third_write})
