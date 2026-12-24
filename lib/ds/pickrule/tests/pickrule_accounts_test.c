#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/pickrule/pickrule.h"
#include "lib/ds/pickrule/tests/pickrule_kit.h"

static pickrule_kit g_kit;

static void takes(ctest_t *test, uint64_t account, pickrule_reason reason) {
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.account, account);
    CHECK_EQ_U64(test, g_kit.answer.reason, reason);
}

static void refuses(ctest_t *test, uint64_t account, pickrule_reason reason) {
    g_kit.rows.rung_count = 1;
    takes(test, 0, PICKRULE_NOTHING_FITS);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, 1);
    CHECK_EQ_U64(test, g_kit.answer.refused[0].account, account);
    CHECK_EQ_U64(test, g_kit.answer.refused[0].reason, reason);
}

static void only_ben_has_one(void) {
    pickrule_kit_fill(&g_kit);
    g_kit.accounts[KIT_AT_NEWER].owner = KIT_CLEO;
    g_kit.accounts[KIT_AT_OLDEST].owner = KIT_CLEO;
}

static void r2_the_account_of_another_person_is_never_used(ctest_t *test) {
    only_ben_has_one();
    refuses(test, 0, PICKRULE_NO_ACCOUNT);
    pickrule_kit_lend(&g_kit, KIT_ANA, 0, KIT_NOW_US + 1);
    takes(test, KIT_BEN_NORTH, PICKRULE_TOOK_OLDEST);
    g_kit.loans[0].until_us = KIT_NOW_US;
    refuses(test, KIT_BEN_NORTH, PICKRULE_LOAN_OVER);
    g_kit.loans[0].until_us = KIT_NOW_US - KIT_MINUTE_US;
    refuses(test, KIT_BEN_NORTH, PICKRULE_LOAN_OVER);
    g_kit.loans[0] = (pickrule_loan){KIT_BEN_NORTH, KIT_CLEO, 0, INT64_MAX};
    refuses(test, 0, PICKRULE_NO_ACCOUNT);
    g_kit.loans[0] = (pickrule_loan){KIT_ANA_SOUTH, KIT_ANA, 0, INT64_MAX};
    refuses(test, 0, PICKRULE_NO_ACCOUNT);
}

static void a_loan_holds_for_its_goal(ctest_t *test) {
    only_ben_has_one();
    pickrule_kit_lend(&g_kit, KIT_ANA, KIT_OTHER_GOAL, INT64_MAX);
    refuses(test, KIT_BEN_NORTH, PICKRULE_LOAN_OTHER_GOAL);
    g_kit.loans[0].goal = KIT_GOAL;
    takes(test, KIT_BEN_NORTH, PICKRULE_TOOK_OLDEST);
}

static void a_loan_to_everybody_is_a_loan(ctest_t *test) {
    only_ben_has_one();
    pickrule_kit_lend(&g_kit, 0, 0, KIT_NOW_US + 1);
    takes(test, KIT_BEN_NORTH, PICKRULE_TOOK_OLDEST);
    g_kit.loans[0].until_us = KIT_NOW_US;
    refuses(test, KIT_BEN_NORTH, PICKRULE_LOAN_OVER);
}

static void one_good_loan_of_two_is_enough(ctest_t *test) {
    only_ben_has_one();
    pickrule_kit_lend(&g_kit, KIT_ANA, 0, KIT_NOW_US - 1);
    pickrule_kit_lend(&g_kit, KIT_ANA, KIT_GOAL, KIT_NOW_US + 1);
    takes(test, KIT_BEN_NORTH, PICKRULE_TOOK_OLDEST);
    g_kit.loans[1] = (pickrule_loan){KIT_BEN_NORTH, KIT_ANA, KIT_OTHER_GOAL, INT64_MAX};
    refuses(test, KIT_BEN_NORTH, PICKRULE_LOAN_OVER);
}

static void the_own_oldest_goes_before_an_older_loan(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    pickrule_kit_lend(&g_kit, KIT_ANA, 0, INT64_MAX);
    takes(test, KIT_ANA_OLDEST, PICKRULE_TOOK_OLDEST);
}

static void a_good_loan_goes_before_an_older_one_that_ran_out(ctest_t *test) {
    only_ben_has_one();
    pickrule_kit_lend(&g_kit, KIT_ANA, 0, KIT_NOW_US);
    g_kit.loans[1] = (pickrule_loan){KIT_ANA_OLDEST, KIT_ANA, 0, INT64_MAX};
    g_kit.rows.loan_count = 2;
    takes(test, KIT_ANA_OLDEST, PICKRULE_TOOK_OLDEST);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, 0);
}

static void the_bound_account_goes_before_the_oldest(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    pickrule_kit_bind(&g_kit, KIT_OTHER_GOAL, KIT_ANA_NEWER);
    takes(test, KIT_ANA_OLDEST, PICKRULE_TOOK_OLDEST);
    pickrule_kit_bind(&g_kit, KIT_GOAL, KIT_ANA_NEWER);
    takes(test, KIT_ANA_NEWER, PICKRULE_TOOK_BOUND);
    g_kit.bindings[1].vendor = KIT_SOUTH;
    takes(test, KIT_ANA_OLDEST, PICKRULE_TOOK_OLDEST);
}

static void a_bound_account_is_never_replaced(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    g_kit.vendors[0].change = PICKRULE_CHANGE_BY_ITSELF;
    pickrule_kit_bind(&g_kit, KIT_GOAL, KIT_BEN_NORTH);
    refuses(test, KIT_BEN_NORTH, PICKRULE_NOT_YOURS);
    pickrule_kit_lend(&g_kit, KIT_ANA, 0, KIT_NOW_US);
    refuses(test, KIT_BEN_NORTH, PICKRULE_LOAN_OVER);
    g_kit.bindings[0].account = KIT_ANA_SOUTH;
    refuses(test, KIT_ANA_SOUTH, PICKRULE_BOUND_GONE);
    g_kit.bindings[0].account = 0;
    refuses(test, 0, PICKRULE_BOUND_GONE);
}

static void own_work_uses_only_marked_accounts(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    g_kit.question.own_work = true;
    pickrule_kit_lend(&g_kit, KIT_ANA, 0, INT64_MAX);
    refuses(test, 0, PICKRULE_NO_ACCOUNT);
    g_kit.accounts[KIT_AT_NEWER].for_own_work = true;
    takes(test, KIT_ANA_NEWER, PICKRULE_TOOK_OLDEST);
    g_kit.accounts[KIT_AT_BEN].for_own_work = true;
    g_kit.rows.loan_count = 0;
    takes(test, KIT_BEN_NORTH, PICKRULE_TOOK_OLDEST);
    pickrule_kit_bind(&g_kit, KIT_GOAL, KIT_ANA_NEWER);
    takes(test, KIT_ANA_NEWER, PICKRULE_TOOK_BOUND);
    g_kit.bindings[0].account = KIT_ANA_OLDEST;
    refuses(test, KIT_ANA_OLDEST, PICKRULE_NOT_FOR_OWN_WORK);
}

static void r3_an_empty_account_is_not_replaced_by_its_neighbour(ctest_t *test) {
    static const pickrule_change changes[] = {PICKRULE_CHANGE_UNKNOWN, PICKRULE_CHANGE_NEVER, PICKRULE_CHANGE_BY_PERSON,
                                              (pickrule_change)(PICKRULE_CHANGE_BY_ITSELF + 1)};
    pickrule_kit_fill(&g_kit);
    g_kit.rows.rung_count = 1;
    pickrule_kit_empty(&g_kit, KIT_AT_OLDEST, 1);
    for (uint32_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        g_kit.vendors[0].change = changes[index];
        takes(test, 0, PICKRULE_WAITS);
        CHECK_EQ_U64(test, g_kit.answer.refused_count, 1);
        CHECK_EQ_U64(test, g_kit.answer.refused[0].account, KIT_ANA_OLDEST);
        CHECK_EQ_U64(test, g_kit.answer.refused[0].reason, PICKRULE_NO_ROOM);
    }
    g_kit.rows.vendor_count = 0;
    g_kit.accounts[KIT_AT_OLDEST].login = PICKRULE_LOGIN_KEY;
    g_kit.question.code = PICKRULE_CODE_PRIVATE;
    takes(test, 0, PICKRULE_WAITS);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, 1);
}

static void by_itself_takes_the_neighbour(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    g_kit.rows.rung_count = 1;
    g_kit.vendors[0].change = PICKRULE_CHANGE_BY_ITSELF;
    takes(test, KIT_ANA_OLDEST, PICKRULE_TOOK_OLDEST);
    pickrule_kit_empty(&g_kit, KIT_AT_OLDEST, 1);
    takes(test, KIT_ANA_NEWER, PICKRULE_TOOK_NEIGHBOUR);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, 1);
    CHECK(test, !g_kit.answer.again_known);
    pickrule_kit_empty(&g_kit, KIT_AT_NEWER, 1);
    takes(test, 0, PICKRULE_WAITS);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, 2);
    pickrule_kit_lend(&g_kit, KIT_ANA, 0, KIT_NOW_US);
    takes(test, 0, PICKRULE_WAITS);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, 2);
    g_kit.loans[0].until_us = KIT_NOW_US + 1;
    takes(test, KIT_BEN_NORTH, PICKRULE_TOOK_NEIGHBOUR);
}

static void by_itself_goes_on_from_a_bound_account(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    g_kit.vendors[0].change = PICKRULE_CHANGE_BY_ITSELF;
    pickrule_kit_bind(&g_kit, KIT_GOAL, KIT_ANA_NEWER);
    pickrule_kit_empty(&g_kit, KIT_AT_NEWER, 1);
    takes(test, KIT_ANA_OLDEST, PICKRULE_TOOK_NEIGHBOUR);
    g_kit.accounts[KIT_AT_NEWER].login = (pickrule_login)0;
    refuses(test, KIT_ANA_NEWER, PICKRULE_LOGIN_KIND);
}

static void a_key_follows_a_bound_plan_only_when_the_pace_refuses(ctest_t *test) {
    pickrule_kit_fill(&g_kit);
    g_kit.vendors[0].change = PICKRULE_CHANGE_BY_ITSELF;
    g_kit.accounts[KIT_AT_OLDEST].login = PICKRULE_LOGIN_KEY;
    pickrule_kit_bind(&g_kit, KIT_GOAL, KIT_ANA_NEWER);
    g_kit.question.logins = PICKRULE_LOGIN_KEY;
    refuses(test, KIT_ANA_NEWER, PICKRULE_LOGIN_KIND);
    pickrule_kit_empty(&g_kit, KIT_AT_NEWER, 1);
    refuses(test, KIT_ANA_NEWER, PICKRULE_LOGIN_KIND);
    g_kit.question.logins = PICKRULE_LOGIN_PLAN | PICKRULE_LOGIN_KEY;
    takes(test, KIT_ANA_OLDEST, PICKRULE_TOOK_NEIGHBOUR);
    g_kit.vendors[0].change = PICKRULE_CHANGE_BY_PERSON;
    takes(test, 0, PICKRULE_WAITS);
}

CTEST_SUITE("pickrule_accounts",
            {"r2_the_account_of_another_person_is_never_used", r2_the_account_of_another_person_is_never_used},
            {"a_loan_holds_for_its_goal", a_loan_holds_for_its_goal},
            {"a_loan_to_everybody_is_a_loan", a_loan_to_everybody_is_a_loan},
            {"one_good_loan_of_two_is_enough", one_good_loan_of_two_is_enough},
            {"the_own_oldest_goes_before_an_older_loan", the_own_oldest_goes_before_an_older_loan},
            {"a_good_loan_goes_before_an_older_one_that_ran_out", a_good_loan_goes_before_an_older_one_that_ran_out},
            {"the_bound_account_goes_before_the_oldest", the_bound_account_goes_before_the_oldest},
            {"a_bound_account_is_never_replaced", a_bound_account_is_never_replaced},
            {"own_work_uses_only_marked_accounts", own_work_uses_only_marked_accounts},
            {"r3_an_empty_account_is_not_replaced_by_its_neighbour", r3_an_empty_account_is_not_replaced_by_its_neighbour},
            {"by_itself_takes_the_neighbour", by_itself_takes_the_neighbour},
            {"by_itself_goes_on_from_a_bound_account", by_itself_goes_on_from_a_bound_account},
            {"a_key_follows_a_bound_plan_only_when_the_pace_refuses", a_key_follows_a_bound_plan_only_when_the_pace_refuses})
