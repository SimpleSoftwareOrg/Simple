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
    return fetch(receipt, at_s, OUTCALL_OUTCOME_OK, &done);
}

static uint32_t count_of(uint32_t receipt) {
    const icash_sync_absent *row = icash_sync_absent_of(state(), receipt);
    return row == NULL ? UINT32_MAX : row->count;
}

static bool voided(uint32_t receipt) {
    money_sales_receipt put;
    icash_ended ended;
    icash_done done;
    if (!bench_output(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &put, sizeof put)) return false;
    if (!bench_output(ICASH_ENDED, &ended, sizeof ended)) return false;
    memcpy(&done, ended.done, sizeof done);
    return put.receipt == receipt && put.status == MONEY_RECEIPT_VOID && done.status == MONEY_RECEIPT_VOID;
}

static bool sent_nothing(void) {
    money_sales_receipt put;
    return !bench_output(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &put, sizeof put);
}

static bool ready(uint32_t receipt) {
    return bench_reset() && open_in_money(receipt) && left_open(receipt);
}

static void t_an_open_receipt_absent_three_times_over_two_hours_is_voided(ctest_t *test) {
    money_sales_receipt put;
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && sent_nothing());
    CHECK(test, absent_at(GONE, FIRST_S + HOUR_S) && sent_nothing());
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S));
    CHECK(test, voided(GONE));
    CHECK(test, bench_output(OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &put, sizeof put));
    CHECK_EQ_U64(test, put.reg, MONEY_REG_BAR);
    CHECK_EQ_U64(test, put.kind, MONEY_RECEIPT_SALE);
    CHECK_EQ_I64(test, put.night, outside_money_receipt(bench_money(), GONE)->night);
    CHECK_EQ_I64(test, put.card_cents, 0);
    CHECK(test, icash_sync_absent_of(state(), GONE) == NULL);
}

static void t_three_absent_answers_within_two_hours_settle_nothing(ctest_t *test) {
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + HOUR_S));
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S - 1) && sent_nothing());
    CHECK_EQ_U64(test, count_of(GONE), 3);
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S) && voided(GONE));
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
    CHECK(test, icash_sync_absent_of(state(), GONE) == NULL);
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
    CHECK_EQ_I64(test, icash_sync_absent_of(state(), GONE)->first_utc, FIRST_S + 3 * HOUR_S);
}

static void t_an_absent_receipt_not_left_open_is_never_voided(ctest_t *test) {
    const uint32_t receipt = OTHER;
    CHECK(test, bench_reset() && open_in_money(OTHER));
    CHECK(test, bench_queued(ICASH_LISTING_COMPLETED, &receipt, 1, 0));
    for (int64_t hour = 0; hour < 4; hour++) {
        CHECK(test, absent_at(OTHER, FIRST_S + hour * HOUR_S) && sent_nothing());
    }
    CHECK(test, icash_sync_absent_of(state(), OTHER) == NULL);
}

static void t_a_receipt_money_no_longer_holds_open_is_not_voided(ctest_t *test) {
    icash_ended ended;
    icash_done done;
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + HOUR_S));
    CHECK(test, bench_sales_receipt(GONE, MONEY_RECEIPT_COMPLETE, FIRST_S));
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S) && sent_nothing());
    CHECK(test, bench_output(ICASH_ENDED, &ended, sizeof ended));
    memcpy(&done, ended.done, sizeof done);
    CHECK_EQ_U64(test, done.status, 0);
}

static void t_the_absent_table_survives_a_restart(ctest_t *test) {
    ev_started started = {.starts = 2};
    CHECK(test, ready(GONE));
    CHECK(test, absent_at(GONE, FIRST_S) && absent_at(GONE, FIRST_S + HOUR_S));
    CHECK_EQ_I64(test, bench_fold(EV_KIND_STARTED, &started, sizeof started, false), EVTEST_OK);
    CHECK_EQ_U64(test, icash_sync_queue_len(state()), 0);
    CHECK_EQ_U64(test, count_of(GONE), 2);
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S) && voided(GONE));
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
    CHECK_EQ_I64(test, bench_fold(ICASH_LISTED, &listed, sizeof listed, false), EVTEST_OK);
    CHECK(test, icash_sync_absent_of(state(), GONE) == NULL);
    CHECK(test, absent_at(GONE, FIRST_S + 2 * HOUR_S) && sent_nothing());
}

static bool voided_after_three_answers(void) {
    if (!ready(GONE) || !absent_at(GONE, FIRST_S) || !absent_at(GONE, FIRST_S + HOUR_S)) return false;
    return absent_at(GONE, FIRST_S + 2 * HOUR_S) && voided(GONE) && bench_sales_receipt(GONE, MONEY_RECEIPT_VOID, 0);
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
    CHECK(test, absent_at(GONE, FIRST_S + 3 * HOUR_S) && sent_nothing());
    CHECK_EQ_U64(test, count_of(GONE), 1);
}

static void t_the_table_keeps_sixteen_rows_and_reuses_the_oldest(ctest_t *test) {
    uint32_t ids[ICASH_LISTED_IDS];
    const uint32_t extra = 900;
    for (uint32_t index = 0; index < ICASH_LISTED_IDS; index++) ids[index] = 800 + index;
    CHECK(test, bench_reset() && bench_queued(ICASH_LISTING_OPEN, ids, ICASH_LISTED_IDS, 0));
    CHECK(test, icash_sync_absent_of(state(), 815) != NULL);
    CHECK(test, bench_queued(ICASH_LISTING_OPEN, &extra, 1, 0));
    CHECK(test, icash_sync_absent_of(state(), extra) != NULL);
    CHECK(test, icash_sync_absent_of(state(), 800) == NULL);
    CHECK(test, icash_sync_absent_of(state(), 801) != NULL);
}

CTEST_SUITE("icash_sync_gone",
            {"an_open_receipt_absent_three_times_over_two_hours_is_voided",
             t_an_open_receipt_absent_three_times_over_two_hours_is_voided},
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
            {"a_voided_receipt_comes_back_through_the_completed_pass",
             t_a_voided_receipt_comes_back_through_the_completed_pass},
            {"a_voided_receipt_left_open_again_starts_a_new_count", t_a_voided_receipt_left_open_again_starts_a_new_count},
            {"the_table_keeps_sixteen_rows_and_reuses_the_oldest", t_the_table_keeps_sixteen_rows_and_reuses_the_oldest})
