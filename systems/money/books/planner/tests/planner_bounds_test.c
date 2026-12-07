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

CTEST_SUITE("planner_bounds", {"a_given_amount_equal_to_the_open_amount_is_not_over", t_a_given_amount_equal_to_the_open_amount_is_not_over},
            {"a_reason_without_a_sign_takes_money_in", t_a_reason_without_a_sign_takes_money_in},
            {"card_income_with_nothing_to_balance_is_not_a_sign_refusal", t_card_income_with_nothing_to_balance_is_not_a_sign_refusal})
