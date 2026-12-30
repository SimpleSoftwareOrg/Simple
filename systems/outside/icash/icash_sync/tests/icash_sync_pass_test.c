#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

static icash_sync_sync image;

static const icash_sync_sync *state(void) {
    return bench_sync();
}

static void load(void) {
    image = *bench_sync();
}

static bool save(void) {
    return icash_sync_bench_preset(&image);
}

static bool start(uint16_t operation, uint32_t offset) {
    icash_arg arg = bench_arg(BENCH_EVENING, offset);
    arg.from_utc = BENCH_NOON;
    return bench_in_flight(operation, &arg);
}

static bool finish(uint8_t answer, uint8_t flags, uint32_t rows) {
    icash_done done = bench_done(answer, flags, rows);
    return bench_finish(&done, OUTCALL_OUTCOME_OK);
}

static bool go_on(void) {
    icash_arg arg = bench_arg(BENCH_EVENING + 1, 0);
    arg.flags = ICASH_ARG_GO_ON;
    return bench_in_flight(ICASH_OP_COMPLETED, &arg);
}

static void t_a_completed_pass_sets_the_mark_at_its_end(ctest_t *test) {
    icash_done page = bench_done(ICASH_ANSWER_DATA, 0, 100);
    CHECK(test, icash_sync_bench_reset() && start(ICASH_OP_COMPLETED, 0));
    page.newest_utc = BENCH_EVENING - 30;
    CHECK(test, bench_finish(&page, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->pass_offset, 0);
    CHECK_EQ_I64(test, state()->pass_from_utc, BENCH_EVENING - 31);
    CHECK_EQ_I64(test, state()->newest_utc, BENCH_EVENING - 30);
    CHECK_EQ_I64(test, state()->mark_utc, 0);
    icash_sync_bench_at(BENCH_EVENING + 1);
    CHECK(test, go_on() && finish(ICASH_ANSWER_DATA, ICASH_DONE_END, 4));
    CHECK_EQ_U64(test, state()->pass_active, 0);
    CHECK_EQ_I64(test, state()->mark_utc, BENCH_EVENING - ICASH_SYNC_COMPLETE_LAG_S);
    CHECK_EQ_I64(test, state()->newest_utc, BENCH_EVENING - 30);
}

static void t_an_overflowed_pass_sets_no_mark(ctest_t *test) {
    CHECK(test, icash_sync_bench_reset() && start(ICASH_OP_COMPLETED, 0));
    load();
    image.pass_overflow = 1;
    CHECK(test, save() && finish(ICASH_ANSWER_DATA, ICASH_DONE_END, 4));
    CHECK_EQ_I64(test, state()->mark_utc, 0);
}

static void t_a_mark_sent_by_the_first_page_is_cleared(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    CHECK(test, icash_sync_bench_reset());
    load();
    image.mark_utc = BENCH_NOON;
    arg.mark_utc = BENCH_NOON;
    CHECK(test, save() && bench_in_flight(ICASH_OP_COMPLETED, &arg) && finish(ICASH_ANSWER_DATA, 0, 100));
    CHECK_EQ_I64(test, state()->mark_utc, 0);
}

static bool last_allowed_page(uint8_t flags, int64_t newest_utc) {
    icash_done page = bench_done(ICASH_ANSWER_DATA, flags, 100);
    page.newest_utc = newest_utc;
    if (!icash_sync_bench_reset() || !start(ICASH_OP_COMPLETED, 0)) return false;
    load();
    image.pass_pages = ICASH_SYNC_PASS_PAGES_MAX - 1;
    image.pass_from_utc = BENCH_NOON;
    return save() && bench_finish(&page, OUTCALL_OUTCOME_OK);
}

static void t_a_pass_at_its_limit_moves_the_mark_to_what_it_read(ctest_t *test) {
    CHECK(test, last_allowed_page(0, BENCH_NOON + 500));
    CHECK_EQ_U64(test, state()->pass_active, 0);
    CHECK_EQ_I64(test, state()->mark_utc, BENCH_NOON + 499);
    CHECK(test, last_allowed_page(0, BENCH_EVENING + 500));
    CHECK_EQ_I64(test, state()->mark_utc, BENCH_EVENING - ICASH_SYNC_COMPLETE_LAG_S);
}

static void t_a_pass_at_its_limit_out_of_order_sets_no_mark(ctest_t *test) {
    CHECK(test, last_allowed_page(ICASH_DONE_UNSORTED, BENCH_NOON + 500));
    CHECK_EQ_U64(test, state()->pass_active, 0);
    CHECK_EQ_I64(test, state()->mark_utc, 0);
}

static void t_a_page_of_one_second_is_passed_by_rows(ctest_t *test) {
    icash_done page = bench_done(ICASH_ANSWER_DATA, 0, 100);
    CHECK(test, icash_sync_bench_reset() && start(ICASH_OP_COMPLETED, 0));
    load();
    image.pass_from_utc = BENCH_NOON;
    page.newest_utc = BENCH_NOON + 1;
    CHECK(test, save() && bench_finish(&page, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->pass_offset, 100);
    CHECK_EQ_I64(test, state()->pass_from_utc, BENCH_NOON);
    page.newest_utc = BENCH_NOON + 9;
    CHECK(test, go_on() && bench_finish(&page, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->pass_offset, 0);
    CHECK_EQ_I64(test, state()->pass_from_utc, BENCH_NOON + 8);
}

static void t_a_page_without_a_time_is_passed_by_rows(ctest_t *test) {
    icash_done page = bench_done(ICASH_ANSWER_DATA, 0, 100);
    CHECK(test, icash_sync_bench_reset() && start(ICASH_OP_COMPLETED, 0));
    load();
    image.pass_from_utc = BENCH_NOON;
    page.newest_utc = INT64_MIN;
    CHECK(test, save() && bench_finish(&page, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->pass_offset, 100);
    CHECK_EQ_I64(test, state()->pass_from_utc, BENCH_NOON);
}

static void t_a_pass_within_one_second_reads_on_and_ends_at_its_limit(ctest_t *test) {
    icash_done page = bench_done(ICASH_ANSWER_DATA, 0, 100);
    CHECK(test, icash_sync_bench_reset() && start(ICASH_OP_COMPLETED, 0));
    page.newest_utc = BENCH_NOON + 1;
    for (uint32_t index = 0; index + 1u < ICASH_SYNC_PASS_PAGES_MAX; index++) {
        CHECK(test, bench_finish(&page, OUTCALL_OUTCOME_OK));
        CHECK_EQ_U64(test, state()->pass_offset, (index + 1u) * 100u);
        CHECK(test, go_on());
    }
    CHECK(test, bench_finish(&page, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->pass_active, 0);
    CHECK_EQ_I64(test, state()->mark_utc, BENCH_NOON);
}

static void t_after_a_page_out_of_order_rows_are_counted_to_the_end(ctest_t *test) {
    icash_done page = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_UNSORTED, 100);
    CHECK(test, icash_sync_bench_reset() && start(ICASH_OP_COMPLETED, 0));
    page.newest_utc = BENCH_NOON + 9;
    CHECK(test, bench_finish(&page, OUTCALL_OUTCOME_OK));
    page.flags = 0;
    page.newest_utc = BENCH_NOON + 99;
    CHECK(test, go_on() && bench_finish(&page, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, state()->pass_offset, 200);
    CHECK_EQ_U64(test, state()->pass_overflow, 0);
}

CTEST_SUITE("icash_sync_pass",
            {"a_completed_pass_sets_the_mark_at_its_end", t_a_completed_pass_sets_the_mark_at_its_end},
            {"an_overflowed_pass_sets_no_mark", t_an_overflowed_pass_sets_no_mark},
            {"a_mark_sent_by_the_first_page_is_cleared", t_a_mark_sent_by_the_first_page_is_cleared},
            {"a_pass_at_its_limit_moves_the_mark_to_what_it_read", t_a_pass_at_its_limit_moves_the_mark_to_what_it_read},
            {"a_pass_at_its_limit_out_of_order_sets_no_mark", t_a_pass_at_its_limit_out_of_order_sets_no_mark},
            {"a_page_of_one_second_is_passed_by_rows", t_a_page_of_one_second_is_passed_by_rows},
            {"a_page_without_a_time_is_passed_by_rows", t_a_page_without_a_time_is_passed_by_rows},
            {"a_pass_within_one_second_reads_on_and_ends_at_its_limit", t_a_pass_within_one_second_reads_on_and_ends_at_its_limit},
            {"after_a_page_out_of_order_rows_are_counted_to_the_end", t_after_a_page_out_of_order_rows_are_counted_to_the_end})
