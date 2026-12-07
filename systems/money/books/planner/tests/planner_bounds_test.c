#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/planner/tests/planner_world.h"

static bool bounds_world(void) {
    if (!scene_open() || !scene_match_world()) return false;
    if (scene_line(1, "2026-11-04", -3000, SCENE_KIND_FEE) != 1) return false;
    if (scene_line(2, "2026-11-05", 1000, SCENE_KIND_TRANSFER_IN) != 2) return false;
    return scene_line(1, "2026-11-06", -1000, SCENE_KIND_FEE) == 3;
}

static void t_a_given_amount_equal_to_the_open_amount_is_not_over(ctest_t *test) {
    books_match_member members[] = {scene_given(BOOKS_MEMBER_LINE, 1, 3000)};
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    CHECK(test, bounds_world());
    CHECK_EQ_U64(test, direct_match(members, 1, &fee)->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, direct_answer()->match, 1);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), 2);
}

static void t_a_reason_without_a_sign_takes_money_in(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 2)};
    scene_why owner = scene_reason(BOOKS_REASON_OWNER);
    CHECK(test, bounds_world());
    CHECK_EQ_U64(test, direct_match(members, 1, &owner)->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, direct_answer()->refusal, 0);
}

static void t_card_income_with_nothing_to_balance_is_not_a_sign_refusal(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 2), scene_member(BOOKS_MEMBER_LINE, 3)};
    scene_why card = scene_reason(BOOKS_REASON_CARD_INCOME);
    CHECK(test, bounds_world());
    CHECK_EQ_U64(test, direct_match(members, 2, &card)->refusal, 13);
    CHECK_EQ_U64(test, direct_answer()->item, 2);
}

static uint32_t void_answers(call_request call) {
    books_void event;
    memset(&event, 0, sizeof event);
    event.call = call;
    event.what = BOOKS_VOID_LINE;
    event.target = 99;
    event.reason = BOOKS_VOID_OTHER;
    (void)direct_handle(BOOKS_VOID, &event, sizeof event);
    return direct_count(BOOKS_ANSWERED_MATCH);
}

static void t_a_call_at_each_edge_is_answered(ctest_t *test) {
    static const uint8_t edges[] = {1, 2, 4, 8, 24, 32, 96};
    CHECK(test, bounds_world());
    for (size_t index = 0; index < sizeof edges; index++) {
        direct_call_edges(edges[index]);
        CHECK_EQ_U64(test, void_answers(direct_call()), 1);
        CHECK_EQ_U64(test, direct_answer()->refusal, PLANNER_FAIL_REJECTED);
    }
    direct_call_edges(0);
}

static void t_a_call_past_an_edge_is_dropped(ctest_t *test) {
    call_request call;
    CHECK(test, bounds_world());
    call = direct_call();
    CHECK_EQ_U64(test, void_answers(call), 1);
    call.ticket.tool = 160;
    CHECK_EQ_U64(test, void_answers(call), 0);
    call = direct_call();
    call.ticket.caller = 0;
    CHECK_EQ_U64(test, void_answers(call), 0);
    call.ticket.caller = 4;
    CHECK_EQ_U64(test, void_answers(call), 0);
    call = direct_call();
    call.args_bytes = 65473;
    CHECK_EQ_U64(test, void_answers(call), 0);
    call = direct_call();
    call.address.system = 0;
    CHECK_EQ_U64(test, void_answers(call), 0);
    call.address.system = 17;
    CHECK_EQ_U64(test, void_answers(call), 0);
    call = direct_call();
    call.address.slot = 0;
    CHECK_EQ_U64(test, void_answers(call), 0);
    call.address.slot = 6;
    CHECK_EQ_U64(test, void_answers(call), 0);
}

static void t_a_call_in_the_first_second_records_and_one_before_it_does_not(ctest_t *test) {
    books_match_member members[] = {scene_member(BOOKS_MEMBER_LINE, 1)};
    scene_why fee = scene_reason(BOOKS_REASON_FEE);
    CHECK(test, bounds_world());
    direct_time(999999);
    CHECK_EQ_U64(test, direct_match(members, 1, &fee)->refusal, PLANNER_FAIL_REJECTED);
    CHECK_EQ_U64(test, direct_answer()->reopens, BOOKS_RECON_REJECT_BAD_FIELD);
    direct_time(1000000);
    CHECK_EQ_U64(test, direct_match(members, 1, &fee)->outcome, BOOKS_OUTCOME_DONE);
    CHECK_EQ_U64(test, direct_count(BOOKS_RECON_MEMBER_ADDED), 2);
}

CTEST_SUITE("planner_bounds", {"a_given_amount_equal_to_the_open_amount_is_not_over", t_a_given_amount_equal_to_the_open_amount_is_not_over},
            {"a_reason_without_a_sign_takes_money_in", t_a_reason_without_a_sign_takes_money_in},
            {"card_income_with_nothing_to_balance_is_not_a_sign_refusal", t_card_income_with_nothing_to_balance_is_not_a_sign_refusal},
            {"a_call_at_each_edge_is_answered", t_a_call_at_each_edge_is_answered},
            {"a_call_past_an_edge_is_dropped", t_a_call_past_an_edge_is_dropped},
            {"a_call_in_the_first_second_records_and_one_before_it_does_not",
             t_a_call_in_the_first_second_records_and_one_before_it_does_not})
