#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/billsum/billsum.h"

static const billsum_line cheap_line = {.price_cents = 100, .pieces = 1};

static void t_a_bill_takes_64_lines_and_refuses_the_65th(ctest_t *test) {
    billsum_total total = {0};
    billsum_total before = {0};
    for (uint32_t index = 0; index < 64; index++) CHECK_EQ_I64(test, billsum_add_line(&total, &cheap_line), BILLSUM_FINE);
    before = total;
    CHECK_EQ_I64(test, billsum_add_line(&total, &cheap_line), BILLSUM_TOO_MANY_LINES);
    CHECK_EQ_MEM(test, &total, sizeof total, &before, sizeof before);
    CHECK_EQ_I64(test, total.turnover_cents, 6400);
}

static void t_the_limits_have_these_numbers(ctest_t *test) {
    CHECK_EQ_I64(test, BILLSUM_LINES, 64);
    CHECK_EQ_I64(test, BILLSUM_PIECES, 99);
    CHECK_EQ_I64(test, BILLSUM_PRICE_CENTS, 100000);
    CHECK_EQ_I64(test, BILLSUM_PERCENT, 99);
    CHECK_EQ_I64(test, BILLSUM_TURNOVER_CENTS, 1000000);
    CHECK_EQ_I64(test, BILLSUM_TIP_CENTS, 50000);
    CHECK_EQ_I64(test, BILLSUM_TIP_STEP_CENTS, 50);
    CHECK_EQ_I64(test, BILLSUM_TIP_RATES, 3);
    CHECK_EQ_I64(test, BILLSUM_NOTES, 2);
    CHECK_EQ_I64(test, BILLSUM_PARTS, 64);
}

static void t_the_reasons_for_a_free_drink_have_these_numbers(ctest_t *test) {
    CHECK_EQ_I64(test, BILLSUM_SOLD, 0);
    CHECK_EQ_I64(test, BILLSUM_HOUSE, 1);
    CHECK_EQ_I64(test, BILLSUM_STAFF, 2);
    CHECK_EQ_I64(test, BILLSUM_PERFORMER, 3);
    CHECK_EQ_I64(test, BILLSUM_SPILLED, 4);
    CHECK_EQ_I64(test, BILLSUM_REASONS, 5);
}

static void t_a_free_drink_counts_pieces_under_its_reason_and_no_cent(ctest_t *test) {
    billsum_total total = {0};
    for (uint8_t reason = 1; reason < 5; reason++) {
        billsum_line line = {.pieces = reason, .reason = reason};
        CHECK_EQ_I64(test, billsum_add_line(&total, &line), BILLSUM_FINE);
    }
    for (uint32_t reason = 0; reason < 5; reason++) CHECK_EQ_U64(test, total.pieces[reason], reason);
    CHECK_EQ_I64(test, total.listed_cents + total.discount_cents + total.turnover_cents + total.due_cents, 0);
}

static void t_a_tip_is_due_but_never_turnover(ctest_t *test) {
    billsum_total total = {0};
    CHECK_EQ_I64(test, billsum_add_line(&total, &cheap_line), BILLSUM_FINE);
    CHECK_EQ_I64(test, billsum_set_tip(&total, 50), BILLSUM_FINE);
    CHECK_EQ_I64(test, billsum_set_tip(&total, 70), BILLSUM_FINE);
    CHECK_EQ_I64(test, total.turnover_cents, 100);
    CHECK_EQ_I64(test, total.tip_cents, 70);
    CHECK_EQ_I64(test, total.due_cents, 170);
}

static void t_a_refused_tip_leaves_the_old_one(ctest_t *test) {
    billsum_total total = {0};
    CHECK_EQ_I64(test, billsum_set_tip(&total, 70), BILLSUM_FINE);
    CHECK_EQ_I64(test, billsum_set_tip(&total, 50001), BILLSUM_BAD_TIP);
    CHECK_EQ_I64(test, total.tip_cents, 70);
    CHECK_EQ_I64(test, total.due_cents, 70);
}

CTEST_SUITE("billsum_limits", {"a_bill_takes_64_lines_and_refuses_the_65th", t_a_bill_takes_64_lines_and_refuses_the_65th},
            {"the_limits_have_these_numbers", t_the_limits_have_these_numbers},
            {"the_reasons_for_a_free_drink_have_these_numbers", t_the_reasons_for_a_free_drink_have_these_numbers},
            {"a_free_drink_counts_pieces_under_its_reason_and_no_cent", t_a_free_drink_counts_pieces_under_its_reason_and_no_cent},
            {"a_tip_is_due_but_never_turnover", t_a_tip_is_due_but_never_turnover},
            {"a_refused_tip_leaves_the_old_one", t_a_refused_tip_leaves_the_old_one})
