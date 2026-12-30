#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/sales/tests/sales_bench.h"
#include "systems/money/money/sales/tests/sales_direct.h"

enum { MICROS = 1000000, NIGHT = BENCH_NIGHT };

static money_sales_shared_sales before;
static direct_sink sink;

static bool put(int64_t bar, int64_t door, uint32_t visitors) {
    money_sales_night_income income = bench_income(NIGHT, bar, door, visitors);
    return bench_put_income(&income) == EVTEST_OK;
}

static bool refused(const money_sales_night_income *income, int64_t time_us, uint8_t reason) {
    money_answered_income answered;
    money_sales_rejected rejected;
    memcpy(&before, bench_part(), sizeof before);
    if (bench_put_income_at(income, time_us) != EVTEST_OK || sales_bench_count() != 2) return false;
    rejected = bench_rejected_at(0);
    answered = bench_income_answer_at(1);
    before.n_rejected++;
    return rejected.reason == reason && rejected.command == MONEY_SALES_COMMAND_NIGHT_TOTALS && rejected.receipt == 0 &&
           rejected.night == income->night && answered.outcome == MONEY_OUTCOME_REFUSED && answered.reason == reason &&
           answered.night == income->night && memcmp(bench_part(), &before, sizeof before) == 0;
}

static int64_t over(int32_t night) {
    return sales_bench_start(night + 1) * MICROS;
}

static void t_a_new_night_stores_totals_visitors_and_figures(ctest_t *test) {
    money_sales_night_income income = bench_income(NIGHT, 98000, 28000, 120);
    money_answered_income answered;
    money_sales_night_totals totals;
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_put_income(&income), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_count(), 4);
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_NIGHT_TOTALS_SET);
    CHECK_EQ_U64(test, sales_bench_kind(1), MONEY_SALES_NIGHT_VISITORS_SET);
    CHECK(test, bench_figures_follow(2, NIGHT));
    CHECK(test, sales_bench_output(0, &totals, sizeof totals));
    CHECK_EQ_U64(test, totals.reserved, 0);
    answered = bench_income_answer_at(3);
    CHECK_EQ_U64(test, answered.outcome, MONEY_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, answered.before_source, MONEY_SOURCE_NONE);
    CHECK_EQ_I64(test, answered.before_bar_cents, 0);
    CHECK_EQ_MEM(test, &answered.call, sizeof answered.call, &income.call, sizeof income.call);
    CHECK_EQ_U64(test, bench_part()->nights[0].source, MONEY_SOURCE_TOTALS);
    CHECK_EQ_I64(test, bench_part()->nights[0].bar_cents, 98000);
    CHECK_EQ_I64(test, bench_part()->nights[0].door_cents, 28000);
    CHECK_EQ_U64(test, bench_part()->nights[0].visitors, 120);
}

static void t_the_same_values_again_store_nothing(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK(test, put(98000, 28000, 120));
    memcpy(&before, bench_part(), sizeof before);
    CHECK(test, put(98000, 28000, 120));
    CHECK_EQ_U64(test, sales_bench_count(), 1);
    CHECK_EQ_U64(test, bench_income_answer_at(0).outcome, MONEY_OUTCOME_UNCHANGED);
    CHECK(test, put(98000, 28000, 0));
    CHECK_EQ_U64(test, sales_bench_count(), 1);
    CHECK_EQ_U64(test, bench_income_answer_at(0).outcome, MONEY_OUTCOME_UNCHANGED);
    CHECK_EQ_U64(test, bench_income_answer_at(0).before_visitors, 120);
    CHECK_EQ_MEM(test, bench_part(), sizeof before, &before, sizeof before);
}

static void t_other_values_correct_the_night_and_answer_the_old_ones(ctest_t *test) {
    money_answered_income answered;
    CHECK(test, sales_bench_open());
    CHECK(test, put(70000, 28000, 110));
    CHECK(test, put(98000, 28000, 0));
    CHECK_EQ_U64(test, sales_bench_count(), 2);
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_NIGHT_TOTALS_SET);
    answered = bench_income_answer_at(1);
    CHECK_EQ_U64(test, answered.outcome, MONEY_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, answered.before_source, MONEY_SOURCE_TOTALS);
    CHECK_EQ_I64(test, answered.before_bar_cents, 70000);
    CHECK_EQ_I64(test, answered.before_door_cents, 28000);
    CHECK_EQ_U64(test, answered.before_visitors, 110);
    CHECK_EQ_I64(test, bench_part()->nights[0].bar_cents, 98000);
    CHECK_EQ_U64(test, bench_part()->nights[0].visitors, 110);
    CHECK_EQ_U64(test, bench_part()->n_nights, 1);
}

static void t_other_visitors_alone_store_only_the_visitors(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_store_totals(NIGHT, 70000, 28000), EVTEST_OK);
    CHECK(test, put(70000, 28000, 95));
    CHECK_EQ_U64(test, sales_bench_count(), 2);
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_NIGHT_VISITORS_SET);
    CHECK_EQ_U64(test, bench_income_answer_at(1).outcome, MONEY_OUTCOME_CHANGED);
    CHECK_EQ_U64(test, bench_income_answer_at(1).before_visitors, 0);
    CHECK_EQ_U64(test, bench_part()->nights[0].visitors, 95);
}

static void t_a_night_with_receipts_is_refused(ctest_t *test) {
    money_sales_receipt sale = bench_sale(11, NIGHT);
    money_sales_receipt open = bench_in_state(12, MONEY_RECEIPT_OPEN);
    money_sales_night_income income = bench_income(NIGHT, 98000, 28000, 120);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_store_receipt(&sale), EVTEST_OK);
    CHECK(test, refused(&income, over(NIGHT), SALES_REJECT_HAS_RECEIPTS));
    CHECK_EQ_U64(test, bench_income_answer_at(1).before_source, MONEY_SOURCE_RECEIPTS);
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_store_receipt(&open), EVTEST_OK);
    CHECK(test, refused(&income, over(NIGHT), SALES_REJECT_HAS_RECEIPTS));
}

static void t_a_night_that_is_not_over_is_refused(ctest_t *test) {
    money_sales_night_income income = bench_income(NIGHT, 98000, 28000, 120);
    CHECK(test, sales_bench_open());
    CHECK(test, refused(&income, over(NIGHT) - 1, SALES_REJECT_BAD_TIME));
    CHECK(test, refused(&income, sales_bench_start(NIGHT) * MICROS, SALES_REJECT_BAD_TIME));
    CHECK_EQ_I64(test, bench_put_income_at(&income, over(NIGHT)), EVTEST_OK);
    CHECK_EQ_U64(test, bench_income_answer_at(3).outcome, MONEY_OUTCOME_CHANGED);
}

static void t_an_unknown_time_is_refused(ctest_t *test) {
    money_sales_night_income income = bench_income(NIGHT, 98000, 28000, 120);
    money_sales_rejected rejected;
    memset(&before, 0, sizeof before);
    direct_income(&before, &income, INT64_MIN, &sink);
    CHECK_EQ_U64(test, sink.commits, 2);
    CHECK_EQ_U64(test, sink.kinds[0], MONEY_SALES_REJECTED);
    memcpy(&rejected, sink.bytes[0], sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, SALES_REJECT_BAD_TIME);
}

static void t_bad_figures_are_refused_in_the_order_of_the_checks(ctest_t *test) {
    money_sales_night_income income = bench_income(MONEY_NIGHT_MIN - 1, -1, 0, 0);
    CHECK(test, sales_bench_open());
    CHECK(test, refused(&income, 0, SALES_REJECT_BAD_NIGHT));
    income.night = MONEY_NIGHT_MAX + 1;
    CHECK(test, refused(&income, 0, SALES_REJECT_BAD_NIGHT));
    income.night = NIGHT;
    CHECK(test, refused(&income, 0, SALES_REJECT_BAD_AMOUNT));
    income.bar_cents = MONEY_NIGHT_MAX_CENTS + 1;
    CHECK(test, refused(&income, over(NIGHT), SALES_REJECT_BAD_AMOUNT));
    income = bench_income(NIGHT, 0, -1, 0);
    CHECK(test, refused(&income, over(NIGHT), SALES_REJECT_BAD_AMOUNT));
    income.door_cents = MONEY_NIGHT_MAX_CENTS + 1;
    CHECK(test, refused(&income, over(NIGHT), SALES_REJECT_BAD_AMOUNT));
    income = bench_income(NIGHT, 0, 0, MONEY_NIGHT_MAX_VISITORS + 1);
    CHECK(test, refused(&income, over(NIGHT), SALES_REJECT_BAD_AMOUNT));
    income = bench_income(NIGHT, MONEY_NIGHT_MAX_CENTS, MONEY_NIGHT_MAX_CENTS, MONEY_NIGHT_MAX_VISITORS);
    CHECK_EQ_I64(test, bench_put_income(&income), EVTEST_OK);
    CHECK_EQ_U64(test, bench_part()->nights[0].visitors, MONEY_NIGHT_MAX_VISITORS);
}

static void t_a_full_table_refuses_a_new_night_and_corrects_a_held_one(ctest_t *test) {
    int32_t next = NIGHT + MONEY_SALES_SHARED_NIGHTS_CAP;
    money_sales_night_income income = bench_income(next, 1, 1, 0);
    CHECK(test, sales_bench_open());
    CHECK(test, bench_fill_nights(NIGHT, MONEY_SALES_SHARED_NIGHTS_CAP));
    CHECK(test, refused(&income, over(next), MONEY_SALES_REJECT_FULL));
    CHECK(test, put(300, 400, 5));
    CHECK_EQ_I64(test, bench_part()->nights[0].bar_cents, 300);
}

static void t_a_night_of_nothing_is_a_known_night(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK(test, put(0, 0, 0));
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_NIGHT_TOTALS_SET);
    CHECK_EQ_U64(test, sales_bench_count(), 3);
    CHECK_EQ_U64(test, bench_part()->nights[0].source, MONEY_SOURCE_TOTALS);
}

static void t_a_receipt_after_it_wins_and_forgets_the_visitors(ctest_t *test) {
    money_sales_receipt sale = bench_sale(11, NIGHT);
    CHECK(test, sales_bench_open());
    CHECK(test, put(98000, 28000, 120));
    CHECK_EQ_I64(test, sales_bench_put(&sale), EVTEST_OK);
    CHECK_EQ_U64(test, sales_bench_kind(0), MONEY_SALES_NIGHT_TOTALS_DROPPED);
    CHECK_EQ_U64(test, bench_part()->nights[0].source, MONEY_SOURCE_RECEIPTS);
    CHECK_EQ_U64(test, bench_part()->nights[0].visitors, 0);
    CHECK_EQ_I64(test, bench_part()->nights[0].bar_cents, 4450);
}

static void t_a_broken_call_prefix_is_dropped(ctest_t *test) {
    money_sales_night_income income = bench_income(NIGHT, 98000, 28000, 120);
    memset(&before, 0, sizeof before);
    income.call.address.slot = 0;
    direct_income(&before, &income, over(NIGHT), &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    income = bench_income(NIGHT, 98000, 28000, 120);
    income.call.ticket.caller = CALL_CALLER_DESK;
    direct_income(&before, &income, over(NIGHT), &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    direct_income(NULL, &income, over(NIGHT), &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
}

static void t_old_facts_and_corrections_refold_to_the_same_state(ctest_t *test) {
    CHECK(test, sales_bench_open());
    CHECK_EQ_I64(test, bench_store_totals(NIGHT, 70000, 28000), EVTEST_OK);
    CHECK_EQ_I64(test, bench_store_totals(NIGHT - 7, 1000, 2000), EVTEST_OK);
    CHECK(test, put(98000, 28000, 120));
    CHECK(test, put(98000, 29000, 121));
    memcpy(&before, bench_part(), sizeof before);
    CHECK_EQ_I64(test, evtest_kit_refold(sales_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, bench_part(), sizeof before, &before, sizeof before);
    CHECK_EQ_U64(test, bench_part()->nights[0].visitors, 0);
    CHECK_EQ_U64(test, bench_part()->nights[1].visitors, 121);
}

CTEST_SUITE("sales_income",
            {"a_new_night_stores_totals_visitors_and_figures", t_a_new_night_stores_totals_visitors_and_figures},
            {"the_same_values_again_store_nothing", t_the_same_values_again_store_nothing},
            {"other_values_correct_the_night_and_answer_the_old_ones",
             t_other_values_correct_the_night_and_answer_the_old_ones},
            {"other_visitors_alone_store_only_the_visitors", t_other_visitors_alone_store_only_the_visitors},
            {"a_night_with_receipts_is_refused", t_a_night_with_receipts_is_refused},
            {"a_night_that_is_not_over_is_refused", t_a_night_that_is_not_over_is_refused},
            {"an_unknown_time_is_refused", t_an_unknown_time_is_refused},
            {"bad_figures_are_refused_in_the_order_of_the_checks", t_bad_figures_are_refused_in_the_order_of_the_checks},
            {"a_full_table_refuses_a_new_night_and_corrects_a_held_one",
             t_a_full_table_refuses_a_new_night_and_corrects_a_held_one},
            {"a_night_of_nothing_is_a_known_night", t_a_night_of_nothing_is_a_known_night},
            {"a_receipt_after_it_wins_and_forgets_the_visitors", t_a_receipt_after_it_wins_and_forgets_the_visitors},
            {"a_broken_call_prefix_is_dropped", t_a_broken_call_prefix_is_dropped},
            {"old_facts_and_corrections_refold_to_the_same_state", t_old_facts_and_corrections_refold_to_the_same_state})
