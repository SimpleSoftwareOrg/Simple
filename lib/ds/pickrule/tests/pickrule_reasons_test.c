#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/pickrule/pickrule.h"
#include "lib/ds/pickrule/tests/pickrule_kit.h"

enum { PACES = 7, WORDS = 4, CODES = 4 };

static pickrule_kit g_kit;

static void fill(void) {
    pickrule_kit_fill(&g_kit);
    g_kit.rows.rung_count = 1;
}

static pickrule_reason reason_now(void) {
    pickrule_kit_choose(&g_kit);
    return g_kit.answer.account == 0 ? g_kit.answer.refused[0].reason : PICKRULE_NO_REASON;
}

static void only_the_allowed_kind_of_login(ctest_t *test) {
    fill();
    g_kit.question.logins = PICKRULE_LOGIN_KEY;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_LOGIN_KIND);
    CHECK_EQ_U64(test, g_kit.answer.refused[0].account, KIT_ANA_OLDEST);
    CHECK_EQ_U64(test, g_kit.answer.refused_count, 1);
    g_kit.accounts[KIT_AT_OLDEST].login = PICKRULE_LOGIN_KEY;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_NO_REASON);
    g_kit.question.logins = PICKRULE_LOGIN_PLAN;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_LOGIN_KIND);
}

static void an_unknown_kind_of_login_is_not_allowed(ctest_t *test) {
    fill();
    g_kit.accounts[KIT_AT_OLDEST].login = (pickrule_login)0;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_LOGIN_KIND);
    g_kit.accounts[KIT_AT_OLDEST].login = (pickrule_login)3;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_LOGIN_KIND);
    g_kit.accounts[KIT_AT_OLDEST].login = PICKRULE_LOGIN_PLAN;
    g_kit.question.logins = 0;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_LOGIN_KIND);
}

static void a_plan_runs_only_in_the_program_of_its_vendor(ctest_t *test) {
    fill();
    g_kit.rungs[0].program = KIT_SOUTH_PROGRAM;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_PROGRAM_OF_OTHERS);
    g_kit.accounts[KIT_AT_OLDEST].login = PICKRULE_LOGIN_KEY;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_NO_REASON);
}

static void unknown_is_no(ctest_t *test) {
    static const bool yes[WORDS] = {false, false, true, false};
    for (uint32_t word = 0; word < WORDS; word++) {
        fill();
        g_kit.vendors[0].public_code = (pickrule_word)word;
        CHECK_EQ_U64(test, reason_now(), yes[word] ? PICKRULE_NO_REASON : PICKRULE_PUBLIC_CODE);
        fill();
        g_kit.vendors[0].login_of_others = (pickrule_word)word;
        CHECK_EQ_U64(test, reason_now(), PICKRULE_NO_REASON);
        g_kit.accounts[KIT_AT_OLDEST].of_factory_owner = false;
        CHECK_EQ_U64(test, reason_now(), yes[word] ? PICKRULE_NO_REASON : PICKRULE_LOGIN_OF_OTHERS);
        fill();
        pickrule_kit_empty(&g_kit, KIT_AT_OLDEST, 1);
        g_kit.vendors[0].change = (pickrule_change)word;
        CHECK_EQ_U64(test, reason_now(), word == PICKRULE_CHANGE_BY_ITSELF ? PICKRULE_NO_REASON : PICKRULE_NO_ROOM);
    }
    fill();
    g_kit.vendors[0].own_program = 0;
    g_kit.rungs[0].program = 0;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_PROGRAM_OF_OTHERS);
}

static void a_vendor_without_a_row_is_unknown(ctest_t *test) {
    fill();
    g_kit.vendors[0].number = KIT_CLEO;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_PROGRAM_OF_OTHERS);
    g_kit.accounts[KIT_AT_OLDEST].login = PICKRULE_LOGIN_KEY;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_PUBLIC_CODE);
    g_kit.accounts[KIT_AT_OLDEST].of_factory_owner = false;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_LOGIN_OF_OTHERS);
}

static void private_code_stays_with_models_that_keep_nothing(ctest_t *test) {
    static const pickrule_reason reasons[CODES][WORDS] = {
        {PICKRULE_PRIVATE_CODE, PICKRULE_NO_REASON, PICKRULE_PRIVATE_CODE, PICKRULE_PRIVATE_CODE},
        {PICKRULE_PRIVATE_CODE, PICKRULE_NO_REASON, PICKRULE_PRIVATE_CODE, PICKRULE_PRIVATE_CODE},
        {PICKRULE_NO_REASON, PICKRULE_NO_REASON, PICKRULE_NO_REASON, PICKRULE_NO_REASON},
        {PICKRULE_PRIVATE_CODE, PICKRULE_NO_REASON, PICKRULE_PRIVATE_CODE, PICKRULE_PRIVATE_CODE},
    };
    fill();
    for (uint32_t code = 0; code < CODES; code++) {
        for (uint32_t word = 0; word < WORDS; word++) {
            g_kit.question.code = (pickrule_code)code;
            g_kit.rungs[0].keeps = (pickrule_word)word;
            CHECK_EQ_U64(test, reason_now(), reasons[code][word]);
        }
    }
}

static void unknown_code_may_be_public(ctest_t *test) {
    fill();
    g_kit.vendors[0].public_code = PICKRULE_NO;
    g_kit.question.code = PICKRULE_CODE_PRIVATE;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_NO_REASON);
    g_kit.question.code = PICKRULE_CODE_UNKNOWN;
    CHECK_EQ_U64(test, reason_now(), PICKRULE_PUBLIC_CODE);
}

static void each_answer_of_the_pace_rule(ctest_t *test) {
    static const pickrule_reason reasons[PACES] = {PICKRULE_NOT_MEASURED, PICKRULE_NO_REASON, PICKRULE_STOPPED, PICKRULE_LIMITED,
                                                   PICKRULE_TOO_FAST,     PICKRULE_NO_ROOM,   PICKRULE_NOT_MEASURED};
    static const bool ends[PACES] = {false, false, false, true, true, true, false};
    fill();
    for (uint32_t pace = 0; pace < PACES; pace++) {
        pickrule_kit_empty(&g_kit, KIT_AT_OLDEST, 1);
        g_kit.accounts[KIT_AT_OLDEST].pace = (pickrule_pace)pace;
        CHECK_EQ_U64(test, reason_now(), reasons[pace]);
        CHECK_EQ_U64(test, g_kit.answer.reason, pace == PICKRULE_PACE_NOW ? PICKRULE_TOOK_OLDEST : PICKRULE_WAITS);
        CHECK_EQ_U64(test, g_kit.answer.again_known, ends[pace]);
    }
}

static void a_question_needs_a_person_and_a_goal(ctest_t *test) {
    fill();
    g_kit.accounts[KIT_AT_OLDEST].for_own_work = true;
    g_kit.question.own_work = true;
    g_kit.question.person = 0;
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.account, 0);
    CHECK_EQ_U64(test, g_kit.answer.reason, PICKRULE_NOBODY_ASKS);
    g_kit.question.person = KIT_ANA;
    g_kit.question.goal = 0;
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.account, 0);
    CHECK_EQ_U64(test, g_kit.answer.reason, PICKRULE_NOBODY_ASKS);
}

static void an_account_without_a_number_is_no_account(ctest_t *test) {
    fill();
    g_kit.accounts[KIT_AT_OLDEST].number = 0;
    pickrule_kit_choose(&g_kit);
    CHECK_EQ_U64(test, g_kit.answer.account, KIT_ANA_NEWER);
    pickrule_kit_bind(&g_kit, KIT_GOAL, 0);
    CHECK_EQ_U64(test, reason_now(), PICKRULE_BOUND_GONE);
}

CTEST_SUITE("pickrule_reasons",
            {"only_the_allowed_kind_of_login", only_the_allowed_kind_of_login},
            {"an_unknown_kind_of_login_is_not_allowed", an_unknown_kind_of_login_is_not_allowed},
            {"a_plan_runs_only_in_the_program_of_its_vendor", a_plan_runs_only_in_the_program_of_its_vendor},
            {"unknown_is_no", unknown_is_no},
            {"a_vendor_without_a_row_is_unknown", a_vendor_without_a_row_is_unknown},
            {"private_code_stays_with_models_that_keep_nothing", private_code_stays_with_models_that_keep_nothing},
            {"unknown_code_may_be_public", unknown_code_may_be_public},
            {"each_answer_of_the_pace_rule", each_answer_of_the_pace_rule},
            {"a_question_needs_a_person_and_a_goal", a_question_needs_a_person_and_a_goal},
            {"an_account_without_a_number_is_no_account", an_account_without_a_number_is_no_account})
