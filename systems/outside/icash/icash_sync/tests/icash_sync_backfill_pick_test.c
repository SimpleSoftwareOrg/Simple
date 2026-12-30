#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { OFFSET_S = 7200, DAYS_BACK = 40, FIRST_ID = 7001, SIX_HOURS = 6 * 3600, MICROS = 1000000 };

static icash_sync_sync image;

static bool asked(void) {
    int32_t night = eutime_night(BENCH_NOON, OFFSET_S) - DAYS_BACK;
    return icash_sync_bench_reset() && bench_quiet() && bench_backfill_wanted(night, night + 2);
}

static bool with_queue(uint16_t count) {
    if (!asked()) return false;
    image = *bench_sync();
    for (uint32_t index = 0; index < count; index++) image.backfill.queue[index] = FIRST_ID + index;
    image.backfill.queue_len = count;
    return icash_sync_bench_preset(&image);
}

static uint16_t op_now(void) {
    return bench_sync()->operation;
}

static clockwake_need need_now(void) {
    return icash_sync_need(bench_sync(), bench_money(), icash_sync_bench_venue(), icash_sync_bench_now() * MICROS);
}

static bool done_ok(void) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, 0, 0);
    return bench_finish(&done, OUTCALL_OUTCOME_OK);
}

static void t_lines_go_before_the_next_page_and_pages_carry_the_window(ctest_t *test) {
    CHECK(test, asked() && icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_OP_BACKFILL);
    CHECK_EQ_I64(test, bench_sync()->arg.from_utc, bench_sync()->backfill.from_utc);
    CHECK_EQ_I64(test, bench_sync()->arg.mark_utc, bench_sync()->backfill.until_utc - 1);
    CHECK_EQ_U64(test, bench_sync()->arg.offset, 0);
    CHECK(test, with_queue(1) && icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_OP_LINES);
    CHECK_EQ_U64(test, bench_sync()->arg.item_id, FIRST_ID);
}

static void t_no_page_while_the_queue_lacks_room_for_one(ctest_t *test) {
    CHECK(test, asked());
    image = *bench_sync();
    image.backfill.queue_len = ICASH_BACKFILL_CAP - ICASH_SYNC_PAGE_ROWS + 1;
    image.backfill.queue_head = 1;
    CHECK(test, icash_sync_bench_preset(&image) && icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_OP_LINES);
    image = *bench_sync();
    image.operation = ICASH_SYNC_OPERATION_NONE;
    image.backfill.queue_len = 0;
    image.backfill.listing = 0;
    CHECK(test, icash_sync_bench_preset(&image) && icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_SYNC_OPERATION_NONE);
}

static void t_calls_keep_a_six_second_pace(ctest_t *test) {
    CHECK(test, with_queue(3) && icash_sync_bench_tick(0) && done_ok());
    CHECK_EQ_U64(test, need_now().seconds, 1);
    CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, need_now().seconds, ICASH_BACKFILL_PACE_S);
    for (uint32_t second = 1; second < ICASH_BACKFILL_PACE_S; second++) {
        CHECK(test, icash_sync_bench_tick(0));
        CHECK_EQ_U64(test, op_now(), ICASH_SYNC_OPERATION_NONE);
    }
    CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_OP_LINES);
    CHECK_EQ_U64(test, bench_sync()->arg.item_id, FIRST_ID + 1);
}

static bool paced_with_live(uint32_t receipt) {
    if (!with_queue(3) || !icash_sync_bench_tick(0) || !done_ok()) return false;
    image = *bench_sync();
    image.queue[image.queue_head % ICASH_SYNC_QUEUE_CAP] = receipt;
    image.queue_len = 1;
    return icash_sync_bench_preset(&image) && icash_sync_bench_tick(0);
}

static void t_a_live_receipt_never_waits_for_the_backfill_pace(ctest_t *test) {
    CHECK(test, paced_with_live(FIRST_ID + 50));
    CHECK(test, bench_sync()->backfill.pace_s > 0);
    CHECK_EQ_U64(test, op_now(), ICASH_OP_RECEIPT);
    CHECK_EQ_U64(test, bench_sync()->arg.item_id, FIRST_ID + 50);
    CHECK(test, done_ok());
    CHECK_EQ_U64(test, bench_sync()->backfill.fetched, 1);
}

static void t_live_work_due_with_the_backfill_goes_first(ctest_t *test) {
    CHECK(test, with_queue(2));
    image = *bench_sync();
    image.queue[0] = FIRST_ID + 50;
    image.queue_len = 1;
    image.pull_wanted = 1;
    image.backfill.pace_s = 0;
    CHECK(test, icash_sync_bench_preset(&image) && icash_sync_bench_tick(0));
    CHECK(test, op_now() != ICASH_OP_LINES && op_now() != ICASH_OP_BACKFILL);
}

static void t_no_backfill_while_a_live_listing_or_detail_is_open(ctest_t *test) {
    CHECK(test, with_queue(2));
    image = *bench_sync();
    image.pass_active = 1;
    CHECK(test, icash_sync_bench_preset(&image) && icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_OP_COMPLETED);
    CHECK(test, with_queue(2));
    image = *bench_sync();
    image.detail_calls = ICASH_SYNC_DETAIL_BUDGET;
    image.detail_window_utc = icash_sync_bench_now() - 10;
    image.queue[0] = FIRST_ID + 50;
    image.queue_len = 1;
    CHECK(test, icash_sync_bench_preset(&image) && icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_SYNC_OPERATION_NONE);
    CHECK(test, need_now().seconds > ICASH_BACKFILL_PACE_S);
}

static void t_nothing_starts_while_an_event_runs(ctest_t *test) {
    CHECK(test, with_queue(2));
    CHECK(test, icash_sync_bench_cal_event(1, BENCH_EVENING - 3600, BENCH_EVENING + SIX_HOURS, BENCH_CAL_PUBLISHED));
    CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_SYNC_OPERATION_NONE);
    CHECK(test, need_now().seconds >= ICASH_BACKFILL_EVENT_S);
    icash_sync_bench_at(BENCH_EVENING + SIX_HOURS + ICASH_RUNNING_TAIL_S + 1);
    CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_OP_LINES);
}

static void t_live_work_due_or_running_goes_first(ctest_t *test) {
    CHECK(test, with_queue(2));
    image = *bench_sync();
    image.pull_wanted = 1;
    CHECK(test, icash_sync_bench_preset(&image) && icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_OP_GROUPS);
    CHECK(test, with_queue(2));
    image = *bench_sync();
    image.queue[0] = FIRST_ID + 50;
    image.queue_len = 1;
    CHECK(test, icash_sync_bench_preset(&image) && icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_OP_RECEIPT);
    CHECK(test, with_queue(2));
    image = *bench_sync();
    image.pass_active = 1;
    CHECK(test, icash_sync_bench_preset(&image) && icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_OP_COMPLETED);
}

static bool held_by(uint32_t count, uint32_t seconds) {
    if (!with_queue(2)) return false;
    image = *bench_sync();
    image.left_s[count] = seconds;
    image.retry_set = count == ICASH_SYNC_COUNT_RETRY ? 1 : 0;
    image.config_set = count == ICASH_SYNC_COUNT_CONFIG ? 1 : 0;
    image.not_configured = count == ICASH_SYNC_COUNT_CONFIG ? 1 : 0;
    return icash_sync_bench_preset(&image) && icash_sync_bench_tick(0) && op_now() == ICASH_SYNC_OPERATION_NONE;
}

static void t_live_back_off_and_pause_hold_the_backfill(ctest_t *test) {
    CHECK(test, held_by(ICASH_SYNC_COUNT_PAUSE, 30));
    CHECK(test, held_by(ICASH_SYNC_COUNT_RETRY, 30));
    CHECK(test, held_by(ICASH_SYNC_COUNT_CONFIG, 30));
}

static void t_a_live_retry_after_holds_the_backfill_to_its_end(ctest_t *test) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    CHECK(test, with_queue(2));
    CHECK(test, bench_in_flight(ICASH_OP_ITEMS, &arg) && icash_sync_bench_limited(20));
    image = *bench_sync();
    image.pull_active = 0;
    image.pull_wanted = 0;
    CHECK(test, icash_sync_bench_preset(&image));
    for (uint32_t second = 0; second < 20; second++) CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_SYNC_OPERATION_NONE);
    CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, op_now(), ICASH_OP_LINES);
}

static void t_the_request_wakes_the_sync_at_once(ctest_t *test) {
    CHECK(test, icash_sync_bench_reset() && bench_quiet() && icash_sync_bench_tick(0));
    CHECK(test, need_now().seconds > ICASH_BACKFILL_EVENT_S);
    CHECK(test, asked());
    CHECK(test, need_now().seconds <= 1);
}

CTEST_SUITE("icash_sync_backfill_pick",
            {"lines_go_before_the_next_page_and_pages_carry_the_window",
             t_lines_go_before_the_next_page_and_pages_carry_the_window},
            {"no_page_while_the_queue_lacks_room_for_one", t_no_page_while_the_queue_lacks_room_for_one},
            {"calls_keep_a_six_second_pace", t_calls_keep_a_six_second_pace},
            {"a_live_receipt_never_waits_for_the_backfill_pace", t_a_live_receipt_never_waits_for_the_backfill_pace},
            {"live_work_due_with_the_backfill_goes_first", t_live_work_due_with_the_backfill_goes_first},
            {"no_backfill_while_a_live_listing_or_detail_is_open", t_no_backfill_while_a_live_listing_or_detail_is_open},
            {"a_live_retry_after_holds_the_backfill_to_its_end", t_a_live_retry_after_holds_the_backfill_to_its_end},
            {"nothing_starts_while_an_event_runs", t_nothing_starts_while_an_event_runs},
            {"live_work_due_or_running_goes_first", t_live_work_due_or_running_goes_first},
            {"live_back_off_and_pause_hold_the_backfill", t_live_back_off_and_pause_hold_the_backfill},
            {"the_request_wakes_the_sync_at_once", t_the_request_wakes_the_sync_at_once})
