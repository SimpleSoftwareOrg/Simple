#include "ctest/ctest.h"
#include "systems/money/books/planner/tests/planner_world.h"

static const char held_iban[] = "BG51EXMP96611020345678";

static bool held_world(void) {
    uint8_t expense = LEDGER_SHARED_KIND_EXPENSE, supplies = LEDGER_SHARED_CATEGORY_SUPPLIES;
    if (!scene_open() || !scene_match_world()) return false;
    if (scene_line(2, "2026-11-08", -5000, SCENE_KIND_TRANSFER_OUT) != 1) return false;
    if (scene_line(2, "2026-11-09", -5000, SCENE_KIND_TRANSFER_OUT) != 2) return false;
    if (scene_request(5000, held_iban, "2026-11-01") != 1 || scene_request(4000, held_iban, "2026-11-01") != 2) return false;
    if (scene_cash("2026-11-05", -3000, expense, supplies) != 1 || scene_cash("2026-11-06", -3000, expense, supplies) != 2) return false;
    return scene_invoice(3000, INVOICES_KIND_INVOICE, "H1", NULL) == 1;
}

static const books_answered *pair(uint8_t kind, uint32_t ref, uint8_t other_kind, uint32_t other_ref) {
    books_match_member members[] = {scene_member(kind, ref), scene_member(other_kind, other_ref)};
    scene_why none = scene_reason(0);
    return direct_match(members, 2, &none);
}

static void t_a_paid_request_is_held(ctest_t *test) {
    CHECK(test, held_world());
    CHECK_EQ_U64(test, pair(BOOKS_MEMBER_LINE, 1, BOOKS_MEMBER_REQUEST, 1)->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, pair(BOOKS_MEMBER_LINE, 2, BOOKS_MEMBER_REQUEST, 1)->refusal, PLANNER_FAIL_HELD);
    CHECK_EQ_U64(test, direct_answer()->item, 1);
    CHECK_EQ_U64(test, direct_answer()->subject, 1);
}

static void t_a_paid_invoice_is_held(ctest_t *test) {
    CHECK(test, held_world());
    CHECK_EQ_U64(test, pair(BOOKS_MEMBER_CASH, 1, BOOKS_MEMBER_INVOICE, 1)->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, pair(BOOKS_MEMBER_CASH, 2, BOOKS_MEMBER_INVOICE, 1)->refusal, PLANNER_FAIL_HELD);
    CHECK_EQ_U64(test, direct_answer()->item, 1);
}

static void t_an_unknown_request_is_cancelled_and_an_unknown_line_unusable(ctest_t *test) {
    CHECK(test, held_world());
    CHECK_EQ_U64(test, pair(BOOKS_MEMBER_LINE, 1, BOOKS_MEMBER_REQUEST, 99)->refusal, PLANNER_FAIL_CANCELLED);
    CHECK_EQ_U64(test, direct_answer()->subject, 99);
    CHECK_EQ_U64(test, pair(BOOKS_MEMBER_LINE, 99, BOOKS_MEMBER_REQUEST, 1)->refusal, PLANNER_FAIL_UNUSABLE);
    CHECK_EQ_U64(test, direct_answer()->item, 0);
}

static void t_a_request_given_past_its_open_amount_is_over(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_given(BOOKS_MEMBER_REQUEST, 2, 4001)};
    scene_why none = scene_reason(0);
    CHECK(test, held_world());
    CHECK_EQ_U64(test, direct_match(members, 2, &none)->refusal, PLANNER_FAIL_OVER);
    CHECK_EQ_U64(test, direct_answer()->amount_cents, 4000);
}

static void t_a_request_paid_by_its_invoices_takes_any_given_amount(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_given(BOOKS_MEMBER_REQUEST, 2, 4000)};
    scene_why none = scene_reason(0);
    CHECK(test, held_world() && scene_link(1, INVOICES_PAID_BY_REQUEST, 2));
    CHECK(test, direct_match(members, 2, &none)->refusal != PLANNER_FAIL_OVER);
    CHECK_EQ_U64(test, direct_answer()->refusal, PLANNER_FAIL_UNBALANCED);
}

static void t_a_fee_with_nothing_to_balance_is_not_a_sign_refusal(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1), scene_member(BOOKS_MEMBER_LINE, 0)};
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    CHECK(test, held_world());
    members[1].ref = scene_line(2, "2026-11-10", 5000, SCENE_KIND_TRANSFER_IN);
    CHECK_EQ_U64(test, direct_match(members, 2, &fee)->refusal, PLANNER_FAIL_NOTHING_TO_BALANCE);
    CHECK_EQ_U64(test, direct_answer()->item, 2);
}

static void t_apply_stops_before_the_next_month(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 0)};
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    CHECK(test, held_world());
    members[0].ref = scene_line(1, "2026-12-01", -300, SCENE_KIND_FEE);
    CHECK_EQ_U64(test, direct_apply("2026-11-01", 0)->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, direct_match(members, 1, &fee)->outcome, BOOKS_OUTCOME_DONE);
}

static void t_the_last_account_can_be_applied(ctest_t *test) {
    CHECK(test, held_world());
    CHECK_EQ_U64(test, direct_apply("2026-11-01", BOOKS_ACCOUNTS_MAX)->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, direct_count(BOOKS_ANSWERED_MATCH), 1);
    CHECK_EQ_U64(test, direct_answer()->account, BOOKS_ACCOUNTS_MAX);
}

static uint32_t failure_of_line(uint32_t processed, uint32_t line) {
    uint32_t word = 0, failure = PLANNER_FAIL_NONE, found = 0;
    for (uint32_t index = 0; index < processed; index++) {
        planner_outcome outcome = direct_applied(index, &word);
        if ((word & 0x3FFFu) + 1u != line) continue;
        failure = outcome.failure;
        found++;
    }
    return found == 1u ? failure : UINT32_MAX;
}

static void t_a_request_with_too_many_invoices_is_not_recorded(ctest_t *test) {
    const books_answered *answered;
    CHECK(test, scene_open() && scene_old_month());
    for (uint32_t index = 0; index < RULES_LINKED_MAX; index++) {
        uint32_t invoice = scene_invoice(100, INVOICES_KIND_INVOICE, "L1", NULL);
        CHECK(test, invoice != 0u && scene_link(invoice, INVOICES_PAID_BY_REQUEST, 1));
    }
    answered = direct_apply("2026-11-01", 0);
    CHECK_EQ_U64(test, answered->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, failure_of_line(answered->item, 11), PLANNER_FAIL_NOT_RECORDED);
}

static bool mixed_pairs(uint32_t open, uint32_t closed) {
    if (!scene_open() || !scene_match_world() || !scene_close_month("2026-11-01")) return false;
    for (uint32_t pair = 1; pair <= closed + open; pair++) {
        int64_t cents = (int64_t)pair * 100;
        if (scene_line(1, pair <= open ? "2026-12-01" : "2026-11-30", cents, SCENE_KIND_OWN_TRANSFER) == 0) return false;
        if (scene_line(2, "2026-12-01", -cents, SCENE_KIND_OWN_TRANSFER) == 0) return false;
    }
    return true;
}

static void t_apply_keeps_at_most_two_hundred_twenty_four_lines(ctest_t *test) {
    const books_answered *answered;
    CHECK(test, mixed_pairs(30, 180));
    answered = direct_apply("2026-12-01", 0);
    CHECK_EQ_U64(test, answered->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, answered->count, 240);
    CHECK_EQ_U64(test, answered->item, PLANNER_KEPT_MAX);
    CHECK_EQ_U64(test, direct_answer_text().len, PLANNER_KEPT_MAX * PLANNER_APPLY_LINE_BYTES);
}

CTEST_SUITE("planner_held", {"a_paid_request_is_held", t_a_paid_request_is_held},
            {"a_paid_invoice_is_held", t_a_paid_invoice_is_held},
            {"an_unknown_request_is_cancelled_and_an_unknown_line_unusable", t_an_unknown_request_is_cancelled_and_an_unknown_line_unusable},
            {"a_request_given_past_its_open_amount_is_over", t_a_request_given_past_its_open_amount_is_over},
            {"a_request_paid_by_its_invoices_takes_any_given_amount", t_a_request_paid_by_its_invoices_takes_any_given_amount},
            {"a_fee_with_nothing_to_balance_is_not_a_sign_refusal", t_a_fee_with_nothing_to_balance_is_not_a_sign_refusal},
            {"apply_stops_before_the_next_month", t_apply_stops_before_the_next_month},
            {"the_last_account_can_be_applied", t_the_last_account_can_be_applied},
            {"a_request_with_too_many_invoices_is_not_recorded", t_a_request_with_too_many_invoices_is_not_recorded},
            {"apply_keeps_at_most_two_hundred_twenty_four_lines", t_apply_keeps_at_most_two_hundred_twenty_four_lines})
