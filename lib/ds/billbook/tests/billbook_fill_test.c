#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/ds/billbook/tests/billbook_kit.h"

static billbook_answer take(uint32_t bill, uint16_t pieces, uint8_t why) {
    billbook_step step = billbook_kit_step(BILLBOOK_TAKE_BACK, bill);
    step.pieces = pieces;
    step.choice = why;
    return billbook_kit_apply(&step);
}

static billbook_answer tip(uint32_t bill, int64_t cents) {
    billbook_step step = billbook_kit_step(BILLBOOK_TIP, bill);
    step.cents = cents;
    return billbook_kit_apply(&step);
}

static void t_bills_get_running_numbers_from_1(ctest_t *test) {
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_U64(test, billbook_kit_open(), 2);
    CHECK_EQ_U64(test, billbook_find(&billbook_kit_book, 2)->version, 1);
    CHECK_EQ_U64(test, billbook_find(&billbook_kit_book, 2)->opened_by, 7);
    CHECK_EQ_I64(test, billbook_find(&billbook_kit_book, 2)->opened_s, 1000000);
}

static void t_the_last_number_is_21474835(ctest_t *test) {
    billbook_step step = {0};
    billbook_kit_begin();
    billbook_kit_book.last_number = 21474834;
    CHECK_EQ_U64(test, billbook_kit_open(), 21474835);
    step = billbook_kit_step(BILLBOOK_OPEN, 0);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BOOK_FULL);
    CHECK_EQ_U64(test, billbook_reference(21474835, 99), 2147483599);
    CHECK_EQ_U64(test, billbook_reference(21474836, 1), 0);
    CHECK_EQ_U64(test, billbook_reference(12, 100), 0);
    CHECK_EQ_U64(test, billbook_reference(12, 3), 1203);
}

static void t_the_book_holds_96_bills_and_refuses_the_97th(ctest_t *test) {
    billbook_step step = {0};
    billbook_kit_begin();
    for (uint32_t index = 0; index < 96; index++) CHECK_EQ_U64(test, billbook_kit_open(), index + 1);
    step = billbook_kit_step(BILLBOOK_OPEN, 0);
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BOOK_FULL);
    CHECK_EQ_U64(test, billbook_kit_book.last_number, 96);
}

static void t_a_bill_holds_64_lines_and_refuses_the_65th(ctest_t *test) {
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    for (uint32_t index = 0; index < 64; index++) CHECK_EQ_I64(test, billbook_kit_sell(1, 100, 1), BILLBOOK_DONE);
    CHECK_EQ_I64(test, take(1, 1, BILLBOOK_UNDONE), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 100, 1), BILLBOOK_BILL_FULL);
    CHECK_EQ_I64(test, billbook_total(billbook_find(&billbook_kit_book, 1)).turnover_cents, 6300);
}

static void t_a_bill_stops_at_10000_euros(ctest_t *test) {
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 100000, 10), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 1, 1), BILLBOOK_TOO_MUCH);
    CHECK_EQ_I64(test, take(1, 1, BILLBOOK_UNDONE), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 1, 1), BILLBOOK_DONE);
}

static void t_a_line_without_product_price_or_pieces_is_refused(ctest_t *test) {
    billbook_step step = {0};
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 0, 1), BILLBOOK_BAD_LINE);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 100, 100), BILLBOOK_BAD_LINE);
    step = billbook_kit_step(BILLBOOK_LINE, 1);
    step.line = (billsum_line){.price_cents = 100, .pieces = 1};
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_BAD_LINE);
    CHECK_EQ_U64(test, billbook_find(&billbook_kit_book, 1)->lines, 0);
}

static void t_a_line_answers_its_place_and_keeps_who_and_when(ctest_t *test) {
    billbook_step step = {0};
    billbook_result result = {0};
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 200, 1), BILLBOOK_DONE);
    step = billbook_kit_step(BILLBOOK_LINE, 1);
    step.product = 13;
    step.person = 8;
    step.line = (billsum_line){.price_cents = 300, .pieces = 2, .percent_off = 10};
    result = billbook_apply(&billbook_kit_book, &step);
    CHECK_EQ_I64(test, result.answer, BILLBOOK_DONE);
    CHECK_EQ_U64(test, result.line_index, 1);
    CHECK_EQ_U64(test, billbook_find(&billbook_kit_book, 1)->line[1].product, 13);
    CHECK_EQ_U64(test, billbook_find(&billbook_kit_book, 1)->line[1].added_by, 8);
    CHECK_EQ_I64(test, billbook_find(&billbook_kit_book, 1)->line[1].added_s, 1000000);
    CHECK_EQ_I64(test, billbook_total(billbook_find(&billbook_kit_book, 1)).due_cents, 740);
}

static void t_a_line_goes_without_a_reason_for_120_seconds(ctest_t *test) {
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 200, 3), BILLBOOK_DONE);
    billbook_kit_now_s += 120;
    CHECK_EQ_I64(test, take(1, 1, BILLBOOK_UNDONE), BILLBOOK_DONE);
    billbook_kit_now_s += 1;
    CHECK_EQ_I64(test, take(1, 1, BILLBOOK_UNDONE), BILLBOOK_NEEDS_REASON);
    CHECK_EQ_I64(test, take(1, 1, 3), BILLBOOK_NEEDS_REASON);
    CHECK_EQ_I64(test, take(1, 1, BILLBOOK_WRONG_ENTRY), BILLBOOK_DONE);
    CHECK_EQ_I64(test, take(1, 1, BILLBOOK_CHANGED_MIND), BILLBOOK_DONE);
}

static void t_a_line_taken_back_stays_with_who_when_and_why(ctest_t *test) {
    const billbook_line *line = NULL;
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 200, 3), BILLBOOK_DONE);
    billbook_kit_now_s += 5;
    CHECK_EQ_I64(test, take(1, 3, BILLBOOK_CHANGED_MIND), BILLBOOK_DONE);
    line = &billbook_find(&billbook_kit_book, 1)->line[0];
    CHECK_EQ_U64(test, line->taken, 3);
    CHECK_EQ_U64(test, line->sold.pieces, 3);
    CHECK_EQ_U64(test, line->why, 2);
    CHECK_EQ_U64(test, line->taken_by, 7);
    CHECK_EQ_I64(test, line->taken_s, 1000005);
    CHECK_EQ_U64(test, line->unseen, 0);
    CHECK_EQ_I64(test, billbook_total(billbook_find(&billbook_kit_book, 1)).due_cents, 0);
}

static void t_no_more_pieces_go_than_there_are(ctest_t *test) {
    billbook_step step = {0};
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 200, 3), BILLBOOK_DONE);
    CHECK_EQ_I64(test, take(1, 0, BILLBOOK_UNDONE), BILLBOOK_BAD_PIECES);
    CHECK_EQ_I64(test, take(1, 2, BILLBOOK_UNDONE), BILLBOOK_DONE);
    CHECK_EQ_I64(test, take(1, 2, BILLBOOK_UNDONE), BILLBOOK_BAD_PIECES);
    step = billbook_kit_step(BILLBOOK_TAKE_BACK, 1);
    step.pieces = 1;
    step.line_index = 1;
    CHECK_EQ_I64(test, billbook_kit_apply(&step), BILLBOOK_NO_LINE);
}

static void t_after_a_first_payment_a_line_goes_only_with_a_reason_and_unseen(ctest_t *test) {
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_paying(), 1);
    CHECK_EQ_I64(test, take(1, 1, BILLBOOK_WRONG_ENTRY), BILLBOOK_LOCKED);
    CHECK_EQ_I64(test, billbook_kit_trouble(1, 1, BILLBOOK_REFUSED), BILLBOOK_DONE);
    CHECK_EQ_I64(test, take(1, 1, BILLBOOK_UNDONE), BILLBOOK_NEEDS_REASON);
    CHECK_EQ_I64(test, take(1, 1, BILLBOOK_WRONG_ENTRY), BILLBOOK_DONE);
    CHECK_EQ_U64(test, billbook_find(&billbook_kit_book, 1)->line[0].unseen, 1);
}

static void t_a_tip_is_replaced_and_ends_at_500_euros(ctest_t *test) {
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_open(), 1);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 200, 1), BILLBOOK_DONE);
    CHECK_EQ_I64(test, tip(1, 50000), BILLBOOK_DONE);
    CHECK_EQ_I64(test, tip(1, 50001), BILLBOOK_BAD_TIP);
    CHECK_EQ_I64(test, tip(1, -1), BILLBOOK_BAD_TIP);
    CHECK_EQ_I64(test, billbook_total(billbook_find(&billbook_kit_book, 1)).due_cents, 50200);
    CHECK_EQ_I64(test, tip(1, 0), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_total(billbook_find(&billbook_kit_book, 1)).due_cents, 200);
}

static void t_while_the_till_closes_nothing_changes_on_the_bill(ctest_t *test) {
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_paying(), 1);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 200, 1), BILLBOOK_LOCKED);
    CHECK_EQ_I64(test, tip(1, 50), BILLBOOK_LOCKED);
    CHECK_EQ_I64(test, billbook_kit_pay(1, BILLBOOK_CASH), BILLBOOK_LOCKED);
}

static void t_a_bill_that_never_was_and_one_that_is_gone_differ(ctest_t *test) {
    billbook_kit_begin();
    CHECK_EQ_U64(test, billbook_kit_paying(), 1);
    CHECK_EQ_I64(test, billbook_kit_close(1, 500), BILLBOOK_DONE);
    CHECK_EQ_I64(test, billbook_kit_sell(1, 200, 1), BILLBOOK_GONE);
    CHECK_EQ_I64(test, billbook_kit_sell(2, 200, 1), BILLBOOK_NO_BILL);
    CHECK_EQ_I64(test, billbook_kit_sell(0, 200, 1), BILLBOOK_NO_BILL);
}

CTEST_SUITE("billbook_fill", {"bills_get_running_numbers_from_1", t_bills_get_running_numbers_from_1},
            {"the_last_number_is_21474835", t_the_last_number_is_21474835},
            {"the_book_holds_96_bills_and_refuses_the_97th", t_the_book_holds_96_bills_and_refuses_the_97th},
            {"a_bill_holds_64_lines_and_refuses_the_65th", t_a_bill_holds_64_lines_and_refuses_the_65th},
            {"a_bill_stops_at_10000_euros", t_a_bill_stops_at_10000_euros},
            {"a_line_without_product_price_or_pieces_is_refused", t_a_line_without_product_price_or_pieces_is_refused},
            {"a_line_answers_its_place_and_keeps_who_and_when", t_a_line_answers_its_place_and_keeps_who_and_when},
            {"a_line_goes_without_a_reason_for_120_seconds", t_a_line_goes_without_a_reason_for_120_seconds},
            {"a_line_taken_back_stays_with_who_when_and_why", t_a_line_taken_back_stays_with_who_when_and_why},
            {"no_more_pieces_go_than_there_are", t_no_more_pieces_go_than_there_are},
            {"after_a_first_payment_a_line_goes_only_with_a_reason_and_unseen",
             t_after_a_first_payment_a_line_goes_only_with_a_reason_and_unseen},
            {"a_tip_is_replaced_and_ends_at_500_euros", t_a_tip_is_replaced_and_ends_at_500_euros},
            {"while_the_till_closes_nothing_changes_on_the_bill", t_while_the_till_closes_nothing_changes_on_the_bill},
            {"a_bill_that_never_was_and_one_that_is_gone_differ", t_a_bill_that_never_was_and_one_that_is_gone_differ})
