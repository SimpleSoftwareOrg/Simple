#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_backfill/icash_backfill.h"

enum { NIGHT = 20400, FIRST_ID = 9001 };

static icash_backfill backfill;

static void opened(void) {
    memset(&backfill, 0, sizeof backfill);
    (void)icash_backfill_open(&backfill, NIGHT, NIGHT + 1);
}

static void t_a_window_runs_from_the_first_night_to_the_start_after_the_last(ctest_t *test) {
    opened();
    CHECK_EQ_I64(test, backfill.from_utc, eutime_night_start_utc(NIGHT, ICASH_BACKFILL_UTC_OFFSET_S));
    CHECK_EQ_I64(test, backfill.until_utc, eutime_night_start_utc(NIGHT + 2, ICASH_BACKFILL_UTC_OFFSET_S));
    CHECK_EQ_U64(test, backfill.listing, 1);
    CHECK(test, icash_backfill_page_is(&backfill, backfill.from_utc, backfill.until_utc - 1, 0));
    CHECK(test, !icash_backfill_page_is(&backfill, backfill.from_utc, backfill.until_utc, 0));
    CHECK(test, !icash_backfill_open(&backfill, NIGHT + 1, NIGHT));
    CHECK(test, !icash_backfill_open(&backfill, NIGHT, NIGHT + ICASH_BACKFILL_NIGHTS_MAX));
    CHECK(test, icash_backfill_open(&backfill, NIGHT, NIGHT + ICASH_BACKFILL_NIGHTS_MAX - 1));
}

static void t_the_queue_keeps_each_id_once_and_counts_what_finds_it_full(ctest_t *test) {
    opened();
    icash_backfill_push(&backfill, FIRST_ID);
    icash_backfill_push(&backfill, FIRST_ID);
    icash_backfill_push(&backfill, 0);
    icash_backfill_push(&backfill, FIRST_ID + 1);
    CHECK_EQ_U64(test, backfill.queue_len, 2);
    CHECK_EQ_U64(test, backfill.listed, 2);
    icash_backfill_pop(&backfill);
    CHECK_EQ_U64(test, icash_backfill_head(&backfill), FIRST_ID + 1);
    backfill.queue_len = ICASH_BACKFILL_CAP;
    icash_backfill_push(&backfill, FIRST_ID + 2);
    CHECK_EQ_U64(test, backfill.dropped, 1);
    CHECK(test, icash_backfill_work(&backfill));
}

static void t_the_head_wraps_around_the_ring(ctest_t *test) {
    opened();
    backfill.queue_head = ICASH_BACKFILL_CAP - 1;
    icash_backfill_push(&backfill, FIRST_ID);
    icash_backfill_push(&backfill, FIRST_ID + 1);
    CHECK_EQ_U64(test, backfill.queue[ICASH_BACKFILL_CAP - 1], FIRST_ID);
    CHECK_EQ_U64(test, backfill.queue[0], FIRST_ID + 1);
    icash_backfill_pop(&backfill);
    CHECK_EQ_U64(test, backfill.queue_head, 0);
    CHECK_EQ_U64(test, icash_backfill_head(&backfill), FIRST_ID + 1);
}

static void t_failures_double_from_60_to_900(ctest_t *test) {
    static const uint32_t paces[] = {60, 120, 240, 480, 900, 900, 900, 900, 900};
    opened();
    for (uint32_t turn = 0; turn < sizeof paces / sizeof paces[0]; turn++) {
        icash_backfill_failed(&backfill);
        CHECK_EQ_U64(test, backfill.pace_s, paces[turn]);
    }
    CHECK_EQ_U64(test, backfill.streak, ICASH_BACKFILL_STREAK_MAX);
    icash_backfill_limited(&backfill, 0);
    CHECK_EQ_U64(test, backfill.pace_s, ICASH_BACKFILL_LIMITED_S);
    icash_backfill_limited(&backfill, UINT32_MAX);
    CHECK_EQ_U64(test, backfill.pace_s, ICASH_BACKFILL_WAIT_MAX_S);
}

static void t_the_pace_holds_one_fresh_tick(ctest_t *test) {
    opened();
    icash_backfill_started(&backfill);
    CHECK_EQ_U64(test, icash_backfill_left(&backfill, 1), ICASH_BACKFILL_PACE_S);
    icash_backfill_tick(&backfill, 1);
    CHECK_EQ_U64(test, icash_backfill_left(&backfill, 1), ICASH_BACKFILL_PACE_S - 1);
    icash_backfill_tick(&backfill, ICASH_BACKFILL_PACE_S);
    CHECK_EQ_U64(test, backfill.pace_s, 0);
    CHECK_EQ_U64(test, backfill.asked, 1);
}

static void t_pages_and_lines_move_the_backfill(ctest_t *test) {
    opened();
    icash_backfill_page_done(&backfill, false, ICASH_BACKFILL_PAGE_ROWS);
    CHECK_EQ_U64(test, backfill.offset, ICASH_BACKFILL_PAGE_ROWS);
    icash_backfill_page_done(&backfill, true, 3);
    CHECK_EQ_U64(test, backfill.listing, 0);
    CHECK(test, !icash_backfill_work(&backfill));
    icash_backfill_push(&backfill, FIRST_ID);
    icash_backfill_lines_done(&backfill);
    CHECK_EQ_U64(test, backfill.fetched, 1);
    CHECK_EQ_U64(test, backfill.queue_len, 0);
}

static void t_three_unreadable_answers_end_the_page_or_drop_the_head(ctest_t *test) {
    opened();
    icash_backfill_push(&backfill, FIRST_ID);
    for (uint32_t turn = 0; turn < ICASH_BACKFILL_ATTEMPTS_MAX; turn++) icash_backfill_unreadable(&backfill, false);
    CHECK_EQ_U64(test, backfill.queue_len, 0);
    CHECK_EQ_U64(test, backfill.dropped, 1);
    for (uint32_t turn = 0; turn < ICASH_BACKFILL_ATTEMPTS_MAX; turn++) icash_backfill_unreadable(&backfill, true);
    CHECK_EQ_U64(test, backfill.listing, 0);
}

static void t_a_refusal_waits_and_counts_an_attempt_only_when_asked(ctest_t *test) {
    int64_t from_utc = 0;
    int64_t mark_utc = 0;
    uint32_t offset = 1;
    opened();
    icash_backfill_page(&backfill, &from_utc, &mark_utc, &offset);
    CHECK_EQ_I64(test, from_utc, backfill.from_utc);
    CHECK_EQ_I64(test, mark_utc, backfill.until_utc - 1);
    CHECK_EQ_U64(test, offset, 0);
    icash_backfill_refused(&backfill, false, true);
    CHECK_EQ_U64(test, backfill.streak, 1);
    CHECK_EQ_U64(test, backfill.pace_s, ICASH_BACKFILL_BASE_S);
    CHECK_EQ_U64(test, backfill.attempts, 0);
    icash_backfill_refused(&backfill, true, true);
    CHECK_EQ_U64(test, backfill.attempts, 1);
    CHECK_EQ_U64(test, backfill.pace_s, 2 * ICASH_BACKFILL_BASE_S);
}

CTEST_SUITE("icash_backfill",
            {"a_window_runs_from_the_first_night_to_the_start_after_the_last",
             t_a_window_runs_from_the_first_night_to_the_start_after_the_last},
            {"the_queue_keeps_each_id_once_and_counts_what_finds_it_full",
             t_the_queue_keeps_each_id_once_and_counts_what_finds_it_full},
            {"the_head_wraps_around_the_ring", t_the_head_wraps_around_the_ring},
            {"failures_double_from_60_to_900", t_failures_double_from_60_to_900},
            {"the_pace_holds_one_fresh_tick", t_the_pace_holds_one_fresh_tick},
            {"pages_and_lines_move_the_backfill", t_pages_and_lines_move_the_backfill},
            {"three_unreadable_answers_end_the_page_or_drop_the_head",
             t_three_unreadable_answers_end_the_page_or_drop_the_head},
            {"a_refusal_waits_and_counts_an_attempt_only_when_asked",
             t_a_refusal_waits_and_counts_an_attempt_only_when_asked})
