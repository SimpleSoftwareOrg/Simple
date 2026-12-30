#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { OFFSET_S = 7200, DAYS_BACK = 40, NIGHTS = 3, FIRST_ID = 6001, HTTP_TOO_MANY = 429 };

static icash_sync_sync image;

static int32_t first_night(void) {
    return eutime_night(BENCH_NOON, OFFSET_S) - DAYS_BACK;
}

static const icash_backfill *backfill(void) {
    return &bench_sync()->backfill;
}

static bool asked(void) {
    return icash_sync_bench_reset() && bench_quiet() && bench_backfill_wanted(first_night(), first_night() + NIGHTS - 1);
}

static icash_arg page_arg(void) {
    icash_arg arg = bench_arg(BENCH_EVENING, backfill()->offset);
    arg.from_utc = backfill()->from_utc;
    arg.mark_utc = backfill()->until_utc - 1;
    return arg;
}

static bool page_open(void) {
    icash_arg arg = page_arg();
    return bench_in_flight(ICASH_OP_BACKFILL, &arg);
}

static bool lines_open(uint32_t receipt) {
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    arg.item_id = receipt;
    return bench_in_flight(ICASH_OP_LINES, &arg);
}

static bool listed(const uint32_t *ids, uint8_t count) {
    icash_listed chunk = bench_listed(ICASH_LISTING_BACKFILL, ids, count, 0);
    return icash_sync_bench_fold(ICASH_LISTED, &chunk, sizeof chunk, false) == EVTEST_OK;
}

static bool queued_two(void) {
    const uint32_t ids[] = {FIRST_ID, FIRST_ID + 1};
    icash_done done = bench_done(ICASH_ANSWER_DATA, 0, 100);
    return asked() && page_open() && listed(ids, 2) && bench_finish(&done, OUTCALL_OUTCOME_OK);
}

static bool live_counts_untouched(const icash_sync_sync *sync) {
    return sync->left_s[ICASH_SYNC_COUNT_RETRY] == 0 && sync->left_s[ICASH_SYNC_COUNT_CONFIG] == 0 &&
           sync->retry_set == 0 && sync->config_set == 0 && sync->not_configured == 0;
}

static bool live_untouched(void) {
    const icash_sync_sync *sync = bench_sync();
    return sync->last_ok_utc == 0 && sync->last_failure_utc == 0 && sync->fail_streak == 0 &&
           sync->limited_streak == 0 && sync->last_outcome == 0 && sync->relogins == 0 && live_counts_untouched(sync);
}

static void t_a_request_sets_the_window_of_its_nights(ctest_t *test) {
    CHECK(test, asked());
    CHECK_EQ_I64(test, backfill()->from_utc, eutime_night_start_utc(first_night(), OFFSET_S));
    CHECK_EQ_I64(test, backfill()->until_utc, eutime_night_start_utc(first_night() + NIGHTS, OFFSET_S));
    CHECK_EQ_U64(test, backfill()->listing, 1);
    CHECK_EQ_U64(test, backfill()->offset, 0);
    CHECK_EQ_U64(test, backfill()->queue_len, 0);
    CHECK(test, bench_backfill_wanted(first_night(), first_night() + ICASH_BACKFILL_NIGHTS_MAX - 1));
    CHECK_EQ_I64(test, backfill()->until_utc,
                 eutime_night_start_utc(first_night() + ICASH_BACKFILL_NIGHTS_MAX, OFFSET_S));
}

static void t_a_reversed_or_long_window_is_ignored(ctest_t *test) {
    static icash_backfill kept;
    mix_backfill_wanted wild = {.from_night = INT32_MAX - 1, .to_night = INT32_MAX};
    CHECK(test, asked());
    kept = *backfill();
    CHECK(test, bench_backfill_wanted(first_night() + 1, first_night()));
    CHECK(test, bench_backfill_wanted(first_night(), first_night() + ICASH_BACKFILL_NIGHTS_MAX));
    CHECK(test, memcmp(&kept, backfill(), sizeof kept) == 0);
    CHECK_EQ_I64(test, icash_sync_bench_fold(OUTSIDE_FOREIGN_MIX_BACKFILL_WANTED, &wild, sizeof wild, true), EVTEST_OK);
    CHECK(test, memcmp(&kept, backfill(), sizeof kept) == 0);
}

static void t_a_new_request_resets_the_queue_but_keeps_the_back_off(ctest_t *test) {
    CHECK(test, queued_two());
    image = *bench_sync();
    image.backfill.pace_s = 600;
    image.backfill.streak = 3;
    CHECK(test, icash_sync_bench_preset(&image));
    CHECK(test, bench_backfill_wanted(first_night() + 1, first_night() + 1));
    CHECK_EQ_U64(test, backfill()->queue_len, 0);
    CHECK_EQ_U64(test, backfill()->listed, 0);
    CHECK_EQ_U64(test, backfill()->asked, 0);
    CHECK_EQ_U64(test, backfill()->listing, 1);
    CHECK_EQ_U64(test, backfill()->pace_s, 600);
    CHECK_EQ_U64(test, backfill()->streak, 3);
}

static void t_listed_ids_queue_once_while_their_page_is_open(ctest_t *test) {
    const uint32_t ids[] = {FIRST_ID, FIRST_ID + 1, FIRST_ID};
    CHECK(test, asked());
    CHECK(test, listed(ids, 3));
    CHECK_EQ_U64(test, backfill()->queue_len, 0);
    CHECK(test, page_open() && listed(ids, 3));
    CHECK_EQ_U64(test, backfill()->queue_len, 2);
    CHECK_EQ_U64(test, backfill()->listed, 2);
    CHECK_EQ_U64(test, icash_backfill_head(&bench_sync()->backfill), FIRST_ID);
    CHECK_EQ_U64(test, bench_sync()->queue_len, 0);
    CHECK_EQ_I64(test, icash_sync_bench_deliver(ICASH_LISTED, &(icash_listed){.listing = ICASH_LISTING_BACKFILL, .count = 1,
                                                                    .ids = {FIRST_ID + 9}}, sizeof(icash_listed), false),
                 EVTEST_OK);
    CHECK(test, !icash_sync_bench_output(ICASH_QUEUED, &(icash_queued){0}, sizeof(icash_queued)));
}

static void t_a_full_queue_counts_the_dropped(ctest_t *test) {
    const uint32_t ids[] = {FIRST_ID, FIRST_ID + 1};
    CHECK(test, asked());
    image = *bench_sync();
    image.backfill.queue_len = ICASH_BACKFILL_CAP;
    for (uint32_t index = 0; index < ICASH_BACKFILL_CAP; index++) image.backfill.queue[index] = index + 1u;
    CHECK(test, icash_sync_bench_preset(&image) && page_open() && listed(ids, 2));
    CHECK_EQ_U64(test, backfill()->dropped, 2);
    CHECK_EQ_U64(test, backfill()->queue_len, ICASH_BACKFILL_CAP);
}

static void t_a_page_moves_the_offset_and_its_end_ends_the_listing(ctest_t *test) {
    icash_done end = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 40);
    CHECK(test, queued_two());
    CHECK_EQ_U64(test, backfill()->offset, 100);
    CHECK_EQ_U64(test, backfill()->asked, 1);
    CHECK_EQ_U64(test, backfill()->pace_s, ICASH_BACKFILL_PACE_S);
    CHECK(test, page_open() && bench_finish(&end, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, backfill()->listing, 0);
    CHECK_EQ_U64(test, backfill()->offset, 100);
    CHECK(test, live_untouched());
}

static void t_a_lines_call_pops_the_head_and_counts_it(ctest_t *test) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, 0, 0);
    CHECK(test, queued_two() && lines_open(FIRST_ID) && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, backfill()->fetched, 1);
    CHECK_EQ_U64(test, icash_backfill_head(&bench_sync()->backfill), FIRST_ID + 1);
    CHECK(test, lines_open(FIRST_ID + 7) && bench_finish(&done, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, backfill()->fetched, 1);
    CHECK_EQ_U64(test, backfill()->queue_len, 1);
    CHECK(test, live_untouched());
}

static void t_failures_double_the_backfill_pace_only(ctest_t *test) {
    static const uint32_t paces[] = {60, 120, 240, 480, 900, 900};
    CHECK(test, queued_two());
    for (uint32_t turn = 0; turn < sizeof paces / sizeof paces[0]; turn++) {
        CHECK(test, lines_open(FIRST_ID) && bench_finish(NULL, OUTCALL_OUTCOME_TIMEOUT));
        CHECK_EQ_U64(test, backfill()->pace_s, paces[turn]);
        CHECK_EQ_U64(test, backfill()->pace_fresh, 1);
    }
    CHECK(test, live_untouched());
    CHECK_EQ_U64(test, backfill()->queue_len, 2);
    CHECK(test, lines_open(FIRST_ID) && bench_finish(&(icash_done){.answer = ICASH_ANSWER_DATA}, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, backfill()->streak, 0);
}

static void t_limited_waits_without_the_live_counts(ctest_t *test) {
    CHECK(test, queued_two() && lines_open(FIRST_ID) && icash_sync_bench_limited(30));
    CHECK_EQ_U64(test, backfill()->pace_s, 30);
    CHECK(test, lines_open(FIRST_ID) && icash_sync_bench_limited(0));
    CHECK_EQ_U64(test, backfill()->pace_s, ICASH_BACKFILL_LIMITED_S);
    CHECK(test, lines_open(FIRST_ID) && icash_sync_bench_limited(ICASH_SYNC_RETRY_AFTER_MAX_S));
    CHECK_EQ_U64(test, backfill()->pace_s, ICASH_SYNC_RETRY_AFTER_MAX_S);
    CHECK(test, live_untouched());
    CHECK_EQ_U64(test, bench_sync()->left_s[ICASH_SYNC_COUNT_PAUSE], 0);
}

static void t_not_configured_waits_without_the_live_counts(ctest_t *test) {
    icash_ended ended;
    CHECK(test, queued_two() && lines_open(FIRST_ID));
    ended = icash_sync_bench_ending(ICASH_NOTE_NOT_CONFIGURED, OUTCALL_OUTCOME_NOT_CONFIGURED, NULL);
    CHECK(test, icash_sync_bench_ended(&ended));
    CHECK_EQ_U64(test, backfill()->pace_s, ICASH_SYNC_CONFIG_RETRY_S);
    CHECK_EQ_U64(test, backfill()->streak, 0);
    CHECK(test, live_untouched());
    CHECK_EQ_U64(test, bench_sync()->left_s[ICASH_SYNC_COUNT_PAUSE], 0);
}

static void t_three_unreadable_answers_drop_the_head_or_end_the_listing(ctest_t *test) {
    CHECK(test, queued_two());
    for (uint32_t turn = 0; turn < ICASH_SYNC_HEAD_ATTEMPTS_MAX; turn++) {
        CHECK_EQ_U64(test, icash_backfill_head(&bench_sync()->backfill), FIRST_ID);
        CHECK(test, lines_open(FIRST_ID) && bench_finish(NULL, OUTCALL_OUTCOME_BAD_ANSWER));
    }
    CHECK_EQ_U64(test, icash_backfill_head(&bench_sync()->backfill), FIRST_ID + 1);
    CHECK_EQ_U64(test, backfill()->dropped, 1);
    for (uint32_t turn = 0; turn < ICASH_SYNC_HEAD_ATTEMPTS_MAX; turn++) {
        CHECK_EQ_U64(test, backfill()->listing, 1);
        CHECK(test, page_open() && bench_finish(NULL, OUTCALL_OUTCOME_REFUSED));
    }
    CHECK_EQ_U64(test, backfill()->listing, 0);
    CHECK(test, live_untouched());
}

static void t_a_lost_session_never_moves_the_backfill(ctest_t *test) {
    icash_done lost = bench_done(ICASH_ANSWER_SESSION_LOST, ICASH_DONE_LOGIN_ASKED, 0);
    CHECK(test, queued_two() && lines_open(FIRST_ID) && bench_finish(&lost, OUTCALL_OUTCOME_REFUSED));
    CHECK_EQ_U64(test, backfill()->streak, 0);
    CHECK_EQ_U64(test, backfill()->attempts, 0);
    CHECK_EQ_U64(test, backfill()->pace_s, ICASH_BACKFILL_PACE_S);
    CHECK_EQ_U64(test, backfill()->queue_len, 2);
    lost.flags = 0;
    for (uint32_t turn = 0; turn < ICASH_SYNC_HEAD_ATTEMPTS_MAX; turn++) {
        CHECK(test, lines_open(FIRST_ID) && bench_finish(&lost, OUTCALL_OUTCOME_REFUSED));
    }
    CHECK_EQ_U64(test, backfill()->streak, ICASH_SYNC_HEAD_ATTEMPTS_MAX);
    CHECK_EQ_U64(test, backfill()->pace_s, 240);
    CHECK_EQ_U64(test, backfill()->attempts, 0);
    CHECK_EQ_U64(test, icash_backfill_head(&bench_sync()->backfill), FIRST_ID);
    CHECK_EQ_U64(test, backfill()->fetched, 0);
    CHECK(test, live_untouched());
}

static void t_a_live_failure_leaves_the_backfill(ctest_t *test) {
    static icash_backfill kept;
    icash_arg arg = bench_arg(BENCH_EVENING, 0);
    CHECK(test, queued_two());
    kept = *backfill();
    CHECK(test, bench_in_flight(ICASH_OP_ITEMS, &arg) && bench_finish(NULL, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, bench_sync()->fail_streak, 1);
    CHECK(test, bench_in_flight(ICASH_OP_COMPLETED, &arg) && icash_sync_bench_limited(0));
    CHECK(test, memcmp(&kept, backfill(), sizeof kept) == 0);
}

static void t_the_tick_counts_the_pace_down_after_a_fresh_tick(ctest_t *test) {
    CHECK(test, queued_two() && lines_open(FIRST_ID) && bench_finish(NULL, OUTCALL_OUTCOME_TIMEOUT));
    CHECK(test, icash_sync_bench_tick(0));
    CHECK_EQ_U64(test, backfill()->pace_s, 60);
    CHECK_EQ_U64(test, backfill()->pace_fresh, 0);
    CHECK(test, icash_sync_bench_tick(9));
    CHECK_EQ_U64(test, backfill()->pace_s, 50);
    CHECK_EQ_U64(test, bench_sync()->operation, ICASH_SYNC_OPERATION_NONE);
    CHECK(test, icash_sync_bench_tick(49));
    CHECK_EQ_U64(test, bench_sync()->operation, ICASH_OP_LINES);
    CHECK_EQ_U64(test, bench_sync()->arg.item_id, FIRST_ID);
    CHECK_EQ_U64(test, backfill()->pace_s, ICASH_BACKFILL_PACE_S);
}

static void t_a_restart_keeps_the_backfill_and_its_open_call(ctest_t *test) {
    static icash_backfill kept;
    CHECK(test, queued_two() && lines_open(FIRST_ID));
    kept = *backfill();
    CHECK_EQ_I64(test, icash_sync_bench_start(), EVTEST_OK);
    CHECK(test, memcmp(&kept, backfill(), sizeof kept) == 0);
    CHECK_EQ_U64(test, bench_sync()->operation, ICASH_OP_LINES);
    CHECK(test, bench_finish(&(icash_done){.answer = ICASH_ANSWER_DATA}, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, backfill()->fetched, 1);
    CHECK_EQ_I64(test, icash_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, icash_backfill_head(&bench_sync()->backfill), FIRST_ID + 1);
    CHECK_EQ_U64(test, backfill()->offset, 100);
}

CTEST_SUITE("icash_backfill",
            {"a_request_sets_the_window_of_its_nights", t_a_request_sets_the_window_of_its_nights},
            {"a_reversed_or_long_window_is_ignored", t_a_reversed_or_long_window_is_ignored},
            {"a_new_request_resets_the_queue_but_keeps_the_back_off", t_a_new_request_resets_the_queue_but_keeps_the_back_off},
            {"listed_ids_queue_once_while_their_page_is_open", t_listed_ids_queue_once_while_their_page_is_open},
            {"a_full_queue_counts_the_dropped", t_a_full_queue_counts_the_dropped},
            {"a_page_moves_the_offset_and_its_end_ends_the_listing", t_a_page_moves_the_offset_and_its_end_ends_the_listing},
            {"a_lines_call_pops_the_head_and_counts_it", t_a_lines_call_pops_the_head_and_counts_it},
            {"failures_double_the_backfill_pace_only", t_failures_double_the_backfill_pace_only},
            {"limited_waits_without_the_live_counts", t_limited_waits_without_the_live_counts},
            {"not_configured_waits_without_the_live_counts", t_not_configured_waits_without_the_live_counts},
            {"three_unreadable_answers_drop_the_head_or_end_the_listing",
             t_three_unreadable_answers_drop_the_head_or_end_the_listing},
            {"a_lost_session_never_moves_the_backfill", t_a_lost_session_never_moves_the_backfill},
            {"a_live_failure_leaves_the_backfill", t_a_live_failure_leaves_the_backfill},
            {"the_tick_counts_the_pace_down_after_a_fresh_tick", t_the_tick_counts_the_pace_down_after_a_fresh_tick},
            {"a_restart_keeps_the_backfill_and_its_open_call", t_a_restart_keeps_the_backfill_and_its_open_call})
