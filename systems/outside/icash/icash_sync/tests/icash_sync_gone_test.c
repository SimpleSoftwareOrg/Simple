#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { GONE = 501, OTHER = 601, HOUR_S = 3600, FIRST_S = BENCH_EVENING };

static const icash_sync_sync *state(void) {
    return bench_sync();
}

static bool open_in_money(uint32_t receipt) {
    return bench_sales_receipt(receipt, MONEY_RECEIPT_OPEN, 0);
}

static bool left_open(uint32_t receipt) {
    return bench_queued(ICASH_LISTING_OPEN, &receipt, 1, 0);
}

static icash_done answer_of(uint8_t status, uint32_t skipped, uint32_t put) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, 0, 0);
    done.status = status;
    done.skipped = skipped;
    done.put = put;
    return done;
}

static bool fetch(uint32_t receipt, int64_t at_s, uint8_t outcome, const icash_done *done) {
    icash_arg arg = bench_arg(at_s, 0);
    arg.item_id = receipt;
    icash_sync_bench_at(at_s);
    if (!bench_in_flight(ICASH_OP_RECEIPT, &arg)) return false;
    return icash_sync_bench_answer(outcome, done) == EVTEST_OK;
}

static bool absent_at(uint32_t receipt, int64_t at_s) {
    icash_done done = answer_of(0, 1, 0);
    done.flags = ICASH_SYNC_NO_SUCH_RECEIPT;
    return fetch(receipt, at_s, OUTCALL_OUTCOME_OK, &done);
}

static bool unkept_at(uint32_t receipt, int64_t at_s) {
    icash_done done = answer_of(0, 1, 0);
    return fetch(receipt, at_s, OUTCALL_OUTCOME_OK, &done);
}

static uint32_t count_of(uint32_t receipt) {
    const icash_absent_row *row = icash_absent_of(&state()->absent, receipt);
    return row == NULL ? UINT32_MAX : row->count;
}

static uint8_t ended_status(void) {
    icash_ended ended;
    icash_done done;
    if (!icash_sync_bench_output(ICASH_ENDED, &ended, sizeof ended)) return UINT8_MAX;
    memcpy(&done, ended.done, sizeof done);
    return done.status;
}

static bool sent_nothing(void) {
    money_sales_receipt put;
    return !icash_sync_bench_output(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &put, sizeof put) &&
           ended_status() != MONEY_RECEIPT_VOID;
}

static bool put_void(uint32_t receipt) {
    money_sales_receipt put;
    if (!icash_sync_bench_output(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &put, sizeof put)) return false;
    return put.receipt == receipt && put.status == MONEY_RECEIPT_VOID && ended_status() == 0;
}

static bool confirmed(void) {
    money_sales_receipt put;
    return !icash_sync_bench_output(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &put, sizeof put) && ended_status() == MONEY_RECEIPT_VOID;
}

static bool open_pass(void) {
    const uint32_t ids[] = {OTHER};
    icash_listed listed = bench_listed(ICASH_LISTING_OPEN, ids, 1, ICASH_LISTED_END);
    return icash_sync_bench_step(ICASH_LISTED, &listed, sizeof listed, false) == EVTEST_OK;
}

static bool ready(uint32_t receipt) {
    return icash_sync_bench_reset() && open_in_money(receipt) && left_open(receipt);
}

static void t_an_open_receipt_absent_three_times_over_two_hours_is_put_as_void(ctest_t *test) {
    money_sales_receipt put;
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && sent_nothing());
    CHECK(test, absent_at(GONE, FIRST_S + HOUR_S) && sent_nothing());
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S));
    CHECK(test, put_void(GONE));
    CHECK(test, icash_sync_bench_output(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &put, sizeof put));
    CHECK_EQ_U64(test, put.reg, MONEY_REG_BAR);
    CHECK_EQ_U64(test, put.kind, MONEY_RECEIPT_SALE);
    CHECK_EQ_I64(test, put.night, outside_money_receipt(bench_money(), GONE)->night);
    CHECK_EQ_I64(test, put.card_cents, 0);
    CHECK_EQ_U64(test, count_of(GONE), 3);
}

static void t_three_absent_answers_within_two_hours_settle_nothing(ctest_t *test) {
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + HOUR_S));
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S - 1) && sent_nothing());
    CHECK_EQ_U64(test, count_of(GONE), 3);
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S) && put_void(GONE));
}

static void t_two_absent_answers_settle_nothing(ctest_t *test) {
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && sent_nothing());
    CHECK(test, absent_at(GONE, FIRST_S + 5 * HOUR_S) && sent_nothing());
    CHECK_EQ_U64(test, count_of(GONE), 2);
}

static void t_a_fetched_answer_drops_the_absent_row(ctest_t *test) {
    icash_done found = answer_of(MONEY_RECEIPT_OPEN, 0, 1);
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + HOUR_S));
    CHECK(test, fetch(GONE, FIRST_S + 2 * HOUR_S, OUTCALL_OUTCOME_OK, &found) && sent_nothing());
    CHECK(test, icash_absent_of(&state()->absent, GONE) == NULL);
    CHECK(test, absent_at(GONE, FIRST_S + 3 * HOUR_S) && sent_nothing());
}

static void t_a_failed_fetch_clears_the_absent_count(ctest_t *test) {
    icash_done failed = bench_done(ICASH_ANSWER_HTTP_ERROR, 0, 0);
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + HOUR_S));
    CHECK(test, fetch(GONE, FIRST_S + 2 * HOUR_S, OUTCALL_OUTCOME_TIMEOUT, &failed) && sent_nothing());
    CHECK_EQ_U64(test, count_of(GONE), 0);
    CHECK(test, absent_at(GONE, FIRST_S + 3 * HOUR_S) && sent_nothing());
    CHECK_EQ_U64(test, count_of(GONE), 1);
    CHECK_EQ_I64(test, icash_absent_of(&state()->absent, GONE)->first_utc, FIRST_S + 3 * HOUR_S);
}

static void t_an_absent_receipt_not_left_open_is_never_voided(ctest_t *test) {
    const uint32_t receipt = OTHER;
    CHECK(test, icash_sync_bench_reset() && open_in_money(OTHER));
    CHECK(test, bench_queued(ICASH_LISTING_COMPLETED, &receipt, 1, 0));
    for (int64_t hour = 0; hour < 4; hour++) {
        CHECK(test, absent_at(OTHER, FIRST_S + hour * HOUR_S) && sent_nothing());
    }
    CHECK(test, icash_absent_of(&state()->absent, OTHER) == NULL);
}

static void t_a_receipt_money_no_longer_holds_open_is_not_voided(ctest_t *test) {
    icash_ended ended;
    icash_done done;
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + HOUR_S));
    CHECK(test, bench_sales_receipt(GONE, MONEY_RECEIPT_COMPLETE, FIRST_S));
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S) && sent_nothing());
    CHECK(test, icash_sync_bench_output(ICASH_ENDED, &ended, sizeof ended));
    memcpy(&done, ended.done, sizeof done);
    CHECK_EQ_U64(test, done.status, 0);
}

static void t_the_absent_table_survives_a_restart(ctest_t *test) {
    ev_started started = {.starts = 2};
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + HOUR_S));
    CHECK_EQ_I64(test, icash_sync_bench_fold(EV_KIND_STARTED, &started, sizeof started, false), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), 0);
    CHECK_EQ_U64(test, count_of(GONE), 2);
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S) && put_void(GONE));
}

static void t_an_absent_receipt_is_fetched_again_until_settled(ctest_t *test) {
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S));
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), 0);
    CHECK(test, icash_sync_needs_fetch(state(), bench_money(), GONE, MONEY_RECEIPT_OPEN));
}

static void t_a_fetched_left_open_receipt_is_not_fetched_again(ctest_t *test) {
    icash_done found = answer_of(MONEY_RECEIPT_VOID, 0, 1);
    CHECK(test, ready(GONE));
    CHECK(test, fetch(GONE, FIRST_S, OUTCALL_OUTCOME_OK, &found));
    CHECK(test, !icash_sync_needs_fetch(state(), bench_money(), GONE, MONEY_RECEIPT_OPEN));
}

static void t_a_listed_id_drops_its_absent_row(ctest_t *test) {
    const uint32_t ids[] = {GONE};
    icash_listed listed = bench_listed(ICASH_LISTING_OPEN, ids, 1, ICASH_LISTED_END);
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + HOUR_S));
    CHECK_EQ_I64(test, icash_sync_bench_fold(ICASH_LISTED, &listed, sizeof listed, false), EVTEST_OK);
    CHECK(test, icash_absent_of(&state()->absent, GONE) == NULL);
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S) && sent_nothing());
}

static bool put_after_three_answers(void) {
    if (!ready(GONE) || !absent_at(GONE, FIRST_S) || !absent_at(GONE, FIRST_S + HOUR_S)) return false;
    return absent_at(GONE, FIRST_S + 2 * HOUR_S) && put_void(GONE);
}

static bool voided_after_three_answers(void) {
    if (!put_after_three_answers() || !bench_sales_receipt(GONE, MONEY_RECEIPT_VOID, 0) || !open_pass()) return false;
    return icash_sync_queue_head(state()) == GONE && absent_at(GONE, FIRST_S + 3 * HOUR_S) && confirmed();
}

static void t_a_voided_receipt_comes_back_through_the_completed_pass(ctest_t *test) {
    const uint32_t receipt = GONE;
    CHECK(test, voided_after_three_answers());
    CHECK(test, icash_sync_needs_fetch(state(), bench_money(), GONE, MONEY_RECEIPT_COMPLETE));
    CHECK(test, bench_queued(ICASH_LISTING_COMPLETED, &receipt, 1, 0));
    CHECK_EQ_U64(test, icash_sync_queue_head(state()), GONE);
}

static void t_a_voided_receipt_left_open_again_starts_a_new_count(ctest_t *test) {
    CHECK(test, voided_after_three_answers());
    CHECK(test, open_in_money(GONE) && left_open(GONE));
    CHECK_EQ_U64(test, count_of(GONE), 0);
    CHECK(test, absent_at(GONE, FIRST_S + 4 * HOUR_S) && sent_nothing());
    CHECK_EQ_U64(test, count_of(GONE), 1);
}

static void t_money_accepting_the_void_is_confirmed_by_the_next_open_pass(ctest_t *test) {
    CHECK(test, voided_after_three_answers());
    CHECK(test, icash_absent_of(&state()->absent, GONE) == NULL);
    CHECK(test, !icash_sync_needs_fetch(state(), bench_money(), GONE, MONEY_RECEIPT_OPEN));
    CHECK(test, open_pass());
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), 0);
}

static void t_money_refusing_the_void_fetches_the_receipt_again(ctest_t *test) {
    CHECK(test, put_after_three_answers());
    CHECK(test, icash_sync_needs_fetch(state(), bench_money(), GONE, MONEY_RECEIPT_OPEN));
    CHECK(test, open_pass());
    CHECK_EQ_U64(test, icash_sync_queue_head(state()), GONE);
    CHECK(test, absent_at(GONE, FIRST_S + 3 * HOUR_S) && put_void(GONE));
    CHECK_EQ_U64(test, count_of(GONE), 4);
}

static bool refused_every_time(void) {
    if (!put_after_three_answers()) return false;
    for (int64_t put = 1; put < ICASH_ABSENT_PUTS; put++) {
        if (!open_pass() || icash_sync_queue_head(state()) != GONE) return false;
        if (!absent_at(GONE, FIRST_S + (2 + put) * HOUR_S) || !put_void(GONE)) return false;
    }
    return true;
}

static bool given_up(void) {
    return refused_every_time() && open_pass() && absent_at(GONE, FIRST_S + (2 + ICASH_ABSENT_PUTS) * HOUR_S);
}

static void t_a_void_refused_five_times_is_given_up(ctest_t *test) {
    money_sales_receipt put;
    CHECK(test, given_up());
    CHECK(test, !icash_sync_bench_output(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &put, sizeof put));
    CHECK_EQ_U64(test, ended_status(), MONEY_RECEIPT_OPEN);
    CHECK(test, !icash_sync_needs_fetch(state(), bench_money(), GONE, MONEY_RECEIPT_OPEN));
    CHECK(test, open_pass());
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), 0);
}

static void t_a_given_up_receipt_stays_given_up_over_a_restart(ctest_t *test) {
    ev_started started = {.starts = 2};
    CHECK(test, given_up());
    CHECK_EQ_I64(test, icash_sync_bench_fold(EV_KIND_STARTED, &started, sizeof started, false), EVTEST_OK);
    CHECK(test, !icash_sync_needs_fetch(state(), bench_money(), GONE, MONEY_RECEIPT_OPEN));
}

static void t_a_given_up_receipt_seen_in_icash_again_starts_anew(ctest_t *test) {
    const uint32_t receipt = GONE;
    icash_listed listed = bench_listed(ICASH_LISTING_COMPLETED, &receipt, 1, ICASH_LISTED_END);
    CHECK(test, given_up());
    CHECK(test, icash_sync_needs_fetch(state(), bench_money(), GONE, MONEY_RECEIPT_COMPLETE));
    CHECK_EQ_I64(test, icash_sync_bench_fold(ICASH_LISTED, &listed, sizeof listed, false), EVTEST_OK);
    CHECK(test, icash_absent_of(&state()->absent, GONE) == NULL);
}

static void t_a_void_accepted_at_the_last_try_is_confirmed(ctest_t *test) {
    CHECK(test, refused_every_time());
    CHECK(test, bench_sales_receipt(GONE, MONEY_RECEIPT_VOID, 0) && open_pass());
    CHECK(test, absent_at(GONE, FIRST_S + (2 + ICASH_ABSENT_PUTS) * HOUR_S) && confirmed());
}

static void t_an_answer_without_the_no_such_mark_counts_nothing(ctest_t *test) {
    CHECK(test, ready(GONE));
    for (int64_t hour = 0; hour < 4; hour++) CHECK(test, unkept_at(GONE, FIRST_S + hour * HOUR_S) && sent_nothing());
    CHECK(test, icash_absent_of(&state()->absent, GONE) == NULL);
    CHECK(test, !icash_sync_needs_fetch(state(), bench_money(), GONE, MONEY_RECEIPT_OPEN));
}

static void t_an_answer_without_the_no_such_mark_drops_the_count(ctest_t *test) {
    CHECK(test, ready(GONE) && absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + HOUR_S));
    CHECK(test, unkept_at(GONE, FIRST_S + 2 * HOUR_S) && sent_nothing());
    CHECK(test, icash_absent_of(&state()->absent, GONE) == NULL);
}

static void t_a_clock_gone_back_restarts_the_span(ctest_t *test) {
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + HOUR_S));
    CHECK(test, absent_at(GONE, FIRST_S - 3 * HOUR_S) && sent_nothing());
    CHECK_EQ_I64(test, icash_absent_of(&state()->absent, GONE)->first_utc, FIRST_S - 3 * HOUR_S);
    CHECK(test, absent_at(GONE, FIRST_S - HOUR_S - 1) && sent_nothing());
    CHECK(test, absent_at(GONE, FIRST_S - HOUR_S) && put_void(GONE));
}

static void t_a_clock_back_then_forward_counts_the_span_from_the_step_back(ctest_t *test) {
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + 3 * HOUR_S));
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S) && sent_nothing());
    CHECK_EQ_I64(test, icash_absent_of(&state()->absent, GONE)->first_utc, FIRST_S + 2 * HOUR_S);
    CHECK(test, absent_at(GONE, FIRST_S + 3 * HOUR_S) && sent_nothing());
    CHECK(test, absent_at(GONE, FIRST_S + 4 * HOUR_S) && put_void(GONE));
}

static bool sixteen_rows(uint32_t counted) {
    uint32_t ids[ICASH_LISTED_IDS];
    for (uint32_t index = 0; index < ICASH_LISTED_IDS; index++) ids[index] = 800 + index;
    if (!icash_sync_bench_reset() || !bench_queued(ICASH_LISTING_OPEN, ids, ICASH_LISTED_IDS, 0)) return false;
    for (uint32_t index = 0; index < counted; index++) {
        if (!absent_at(ids[index], FIRST_S)) return false;
    }
    return true;
}

static void t_a_new_row_takes_the_place_of_an_uncounted_row_first(ctest_t *test) {
    const uint32_t extra = 900;
    CHECK(test, sixteen_rows(ICASH_LISTED_IDS - 1u));
    CHECK(test, bench_queued(ICASH_LISTING_OPEN, &extra, 1, 0));
    CHECK(test, icash_absent_of(&state()->absent, extra) != NULL);
    CHECK(test, icash_absent_of(&state()->absent, 815) == NULL);
    for (uint32_t receipt = 800; receipt < 815; receipt++) CHECK_EQ_U64(test, count_of(receipt), 1);
}

static void t_a_full_table_of_counted_rows_reuses_the_oldest(ctest_t *test) {
    const uint32_t first = 900, second = 901;
    CHECK(test, sixteen_rows(ICASH_LISTED_IDS));
    CHECK(test, bench_queued(ICASH_LISTING_OPEN, &first, 1, 0));
    CHECK_EQ_U64(test, count_of(first), 0);
    CHECK(test, icash_absent_of(&state()->absent, 800) == NULL);
    CHECK_EQ_U64(test, count_of(801), 1);
    CHECK(test, bench_queued(ICASH_LISTING_OPEN, &second, 1, 0));
    CHECK(test, icash_absent_of(&state()->absent, first) == NULL);
    CHECK_EQ_U64(test, count_of(second), 0);
    CHECK_EQ_U64(test, count_of(801), 1);
}

static void t_a_fold_only_replay_of_a_log_holding_a_void_gives_the_same_state(ctest_t *test) {
    static icash_sync_sync live;
    CHECK(test, voided_after_three_answers());
    CHECK(test, open_in_money(OTHER) && left_open(OTHER) && absent_at(OTHER, FIRST_S + 4 * HOUR_S));
    live = *state();
    CHECK_EQ_I64(test, evtest_kit_refold(icash_sync_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, state(), sizeof live, &live, sizeof live);
    CHECK_EQ_U64(test, count_of(OTHER), 1);
}

CTEST_SUITE("icash_sync_gone",
            {"an_open_receipt_absent_three_times_over_two_hours_is_put_as_void", t_an_open_receipt_absent_three_times_over_two_hours_is_put_as_void},
            {"three_absent_answers_within_two_hours_settle_nothing", t_three_absent_answers_within_two_hours_settle_nothing},
            {"two_absent_answers_settle_nothing", t_two_absent_answers_settle_nothing},
            {"a_fetched_answer_drops_the_absent_row", t_a_fetched_answer_drops_the_absent_row},
            {"a_failed_fetch_clears_the_absent_count", t_a_failed_fetch_clears_the_absent_count},
            {"an_absent_receipt_not_left_open_is_never_voided", t_an_absent_receipt_not_left_open_is_never_voided},
            {"a_receipt_money_no_longer_holds_open_is_not_voided", t_a_receipt_money_no_longer_holds_open_is_not_voided},
            {"the_absent_table_survives_a_restart", t_the_absent_table_survives_a_restart},
            {"an_absent_receipt_is_fetched_again_until_settled", t_an_absent_receipt_is_fetched_again_until_settled},
            {"a_fetched_left_open_receipt_is_not_fetched_again", t_a_fetched_left_open_receipt_is_not_fetched_again},
            {"a_listed_id_drops_its_absent_row", t_a_listed_id_drops_its_absent_row},
            {"a_voided_receipt_comes_back_through_the_completed_pass", t_a_voided_receipt_comes_back_through_the_completed_pass},
            {"a_voided_receipt_left_open_again_starts_a_new_count", t_a_voided_receipt_left_open_again_starts_a_new_count},
            {"money_accepting_the_void_is_confirmed_by_the_next_open_pass", t_money_accepting_the_void_is_confirmed_by_the_next_open_pass},
            {"money_refusing_the_void_fetches_the_receipt_again", t_money_refusing_the_void_fetches_the_receipt_again},
            {"a_void_refused_five_times_is_given_up", t_a_void_refused_five_times_is_given_up},
            {"a_given_up_receipt_stays_given_up_over_a_restart", t_a_given_up_receipt_stays_given_up_over_a_restart},
            {"a_given_up_receipt_seen_in_icash_again_starts_anew", t_a_given_up_receipt_seen_in_icash_again_starts_anew},
            {"a_void_accepted_at_the_last_try_is_confirmed", t_a_void_accepted_at_the_last_try_is_confirmed},
            {"an_answer_without_the_no_such_mark_counts_nothing", t_an_answer_without_the_no_such_mark_counts_nothing},
            {"an_answer_without_the_no_such_mark_drops_the_count", t_an_answer_without_the_no_such_mark_drops_the_count},
            {"a_clock_gone_back_restarts_the_span", t_a_clock_gone_back_restarts_the_span},
            {"a_clock_back_then_forward_counts_the_span_from_the_step_back", t_a_clock_back_then_forward_counts_the_span_from_the_step_back},
            {"a_new_row_takes_the_place_of_an_uncounted_row_first", t_a_new_row_takes_the_place_of_an_uncounted_row_first},
            {"a_full_table_of_counted_rows_reuses_the_oldest", t_a_full_table_of_counted_rows_reuses_the_oldest},
            {"a_fold_only_replay_of_a_log_holding_a_void_gives_the_same_state",
             t_a_fold_only_replay_of_a_log_holding_a_void_gives_the_same_state})
