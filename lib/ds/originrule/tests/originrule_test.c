#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/originrule/originrule.h"

enum {
    OWNER = ORIGINRULE_OWNER,
    USER = ORIGINRULE_USER,
    FACTORY = ORIGINRULE_FACTORY,
    FOREIGN = ORIGINRULE_FOREIGN,
    PLAN = ORIGINRULE_LOGIN_PLAN,
    KEY = ORIGINRULE_LOGIN_KEY,
    BOTH = 3,
    NOTHING = ORIGINRULE_CONTENT_NONE,
    PROTECTED = ORIGINRULE_CONTENT_PROTECTED,
    NO_WAY = ORIGINRULE_OUTSIDE_NONE,
    CHECKED = ORIGINRULE_OUTSIDE_CHECKED,
    DIRECT = ORIGINRULE_OUTSIDE_DIRECT,
    ORIGINS = 6,
    LOGINS = 4,
    CONTENTS = 4,
    OUTSIDES = 5,
    FILL = 7,
    LAST = ORIGINRULE_DIGEST_BYTES - 1
};

static originrule_verdict may(uint32_t worst, uint32_t login, uint32_t content, uint32_t outside) {
    originrule_question question = {(originrule_origin)worst, (originrule_login)login, (originrule_content)content,
                                    (originrule_outside)outside};
    return originrule_may(&question);
}

static uint32_t worst_of(uint32_t left, uint32_t right) {
    return originrule_worst((originrule_origin)left, (originrule_origin)right);
}

static uint32_t logins_of(uint32_t origin) {
    return originrule_logins((originrule_origin)origin);
}

static originrule_yes yes_of(uint32_t person, int fill) {
    originrule_yes yes = {.person = (originrule_origin)person};
    memset(yes.shown, fill, sizeof yes.shown);
    memset(yes.text, fill, sizeof yes.text);
    return yes;
}

static uint32_t agreed(uint32_t origin, const originrule_yes *yes) {
    return originrule_agreed((originrule_origin)origin, yes);
}

static void t_foreign_text_never_gets_a_subscription(ctest_t *test) {
    CHECK_EQ_U64(test, may(FOREIGN, PLAN, NOTHING, NO_WAY), ORIGINRULE_NEEDS_KEY);
    CHECK_EQ_U64(test, may(FOREIGN, PLAN, NOTHING, CHECKED), ORIGINRULE_NEEDS_KEY);
    CHECK_EQ_U64(test, may(FOREIGN, PLAN, NOTHING, DIRECT), ORIGINRULE_NEEDS_KEY);
    CHECK_EQ_U64(test, may(FOREIGN, PLAN, PROTECTED, NO_WAY), ORIGINRULE_NEEDS_KEY);
    CHECK_EQ_U64(test, may(FOREIGN, KEY, NOTHING, NO_WAY), ORIGINRULE_YES);
    CHECK_EQ_U64(test, may(FOREIGN, KEY, NOTHING, CHECKED), ORIGINRULE_YES);
    CHECK_EQ_U64(test, logins_of(FOREIGN), KEY);
}

static void t_our_own_text_may_have_both_logins(ctest_t *test) {
    for (uint32_t origin = OWNER; origin <= FACTORY; origin++) {
        CHECK_EQ_U64(test, logins_of(origin), BOTH);
        CHECK_EQ_U64(test, may(origin, PLAN, NOTHING, NO_WAY), ORIGINRULE_YES);
        CHECK_EQ_U64(test, may(origin, KEY, NOTHING, NO_WAY), ORIGINRULE_YES);
    }
}

static void t_an_unknown_origin_is_foreign(ctest_t *test) {
    static const uint32_t unknown[] = {0, FOREIGN + 1, UINT32_MAX};
    originrule_yes nobody = yes_of(0, FILL);
    for (uint32_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) {
        CHECK_EQ_U64(test, worst_of(unknown[index], OWNER), FOREIGN);
        CHECK_EQ_U64(test, worst_of(OWNER, unknown[index]), FOREIGN);
        CHECK_EQ_U64(test, logins_of(unknown[index]), KEY);
        CHECK_EQ_U64(test, may(unknown[index], PLAN, NOTHING, NO_WAY), ORIGINRULE_NEEDS_KEY);
        CHECK_EQ_U64(test, may(unknown[index], KEY, PROTECTED, DIRECT), ORIGINRULE_ALL_THREE);
        CHECK_EQ_U64(test, agreed(unknown[index], &nobody), FOREIGN);
    }
}

static void t_one_foreign_line_makes_the_whole_result_foreign(ctest_t *test) {
    static const uint32_t read[] = {OWNER, FACTORY, FOREIGN, USER, OWNER};
    static const uint32_t expected[] = {OWNER, FACTORY, FOREIGN, FOREIGN, FOREIGN};
    uint32_t worst = OWNER;
    for (uint32_t index = 0; index < sizeof read / sizeof read[0]; index++) {
        worst = worst_of(worst, read[index]);
        CHECK_EQ_U64(test, worst, expected[index]);
    }
}

static void t_the_worst_is_the_larger_of_the_two(ctest_t *test) {
    for (uint32_t left = OWNER; left <= FOREIGN; left++) {
        for (uint32_t right = OWNER; right <= FOREIGN; right++) CHECK_EQ_U64(test, worst_of(left, right), left > right ? left : right);
    }
}

static void t_all_three_together_are_refused(ctest_t *test) {
    CHECK_EQ_U64(test, may(FOREIGN, KEY, PROTECTED, DIRECT), ORIGINRULE_ALL_THREE);
    CHECK_EQ_U64(test, may(FOREIGN, PLAN, PROTECTED, DIRECT), ORIGINRULE_ALL_THREE);
}

static void t_each_pair_is_allowed(ctest_t *test) {
    CHECK_EQ_U64(test, may(FOREIGN, KEY, PROTECTED, NO_WAY), ORIGINRULE_YES);
    CHECK_EQ_U64(test, may(FOREIGN, KEY, NOTHING, DIRECT), ORIGINRULE_YES);
    for (uint32_t origin = OWNER; origin <= FACTORY; origin++) {
        CHECK_EQ_U64(test, may(origin, PLAN, PROTECTED, DIRECT), ORIGINRULE_YES);
        CHECK_EQ_U64(test, may(origin, KEY, PROTECTED, DIRECT), ORIGINRULE_YES);
    }
}

static void t_a_patch_that_is_checked_is_no_way_out(ctest_t *test) {
    CHECK_EQ_U64(test, may(FOREIGN, KEY, PROTECTED, CHECKED), ORIGINRULE_YES);
}

static void t_what_is_not_known_counts_as_there(ctest_t *test) {
    CHECK_EQ_U64(test, may(FOREIGN, KEY, ORIGINRULE_CONTENT_UNKNOWN, DIRECT), ORIGINRULE_ALL_THREE);
    CHECK_EQ_U64(test, may(FOREIGN, KEY, PROTECTED + 1, DIRECT), ORIGINRULE_ALL_THREE);
    CHECK_EQ_U64(test, may(FOREIGN, KEY, PROTECTED, ORIGINRULE_OUTSIDE_UNKNOWN), ORIGINRULE_ALL_THREE);
    CHECK_EQ_U64(test, may(FOREIGN, KEY, PROTECTED, DIRECT + 1), ORIGINRULE_ALL_THREE);
}

static void t_without_a_known_login_there_is_no_yes(ctest_t *test) {
    CHECK_EQ_U64(test, may(OWNER, 0, NOTHING, NO_WAY), ORIGINRULE_NO_LOGIN);
    CHECK_EQ_U64(test, may(OWNER, BOTH, NOTHING, NO_WAY), ORIGINRULE_NO_LOGIN);
    CHECK_EQ_U64(test, may(0, 0, 0, 0), ORIGINRULE_NO_LOGIN);
}

static void t_a_yes_to_exactly_this_text_makes_it_better(ctest_t *test) {
    originrule_yes owner = yes_of(OWNER, FILL);
    originrule_yes user = yes_of(USER, FILL);
    CHECK_EQ_U64(test, agreed(FOREIGN, &owner), OWNER);
    CHECK_EQ_U64(test, agreed(FOREIGN, &user), USER);
    CHECK_EQ_U64(test, agreed(0, &owner), OWNER);
}

static void t_a_yes_to_another_text_changes_nothing(ctest_t *test) {
    originrule_yes first = yes_of(OWNER, FILL);
    originrule_yes last = yes_of(OWNER, FILL);
    first.shown[0] = FILL + 2;
    last.shown[LAST] = FILL + 2;
    CHECK_EQ_U64(test, agreed(FOREIGN, &first), FOREIGN);
    CHECK_EQ_U64(test, agreed(FOREIGN, &last), FOREIGN);
}

static void t_a_yes_without_a_digest_or_a_person_changes_nothing(ctest_t *test) {
    static const uint32_t no_person[] = {0, FACTORY, FOREIGN, FOREIGN + 1};
    originrule_yes empty = yes_of(OWNER, 0);
    CHECK_EQ_U64(test, agreed(FOREIGN, &empty), FOREIGN);
    for (uint32_t index = 0; index < sizeof no_person / sizeof no_person[0]; index++) {
        originrule_yes yes = yes_of(no_person[index], FILL);
        CHECK_EQ_U64(test, agreed(FOREIGN, &yes), FOREIGN);
    }
}

static void t_a_yes_never_makes_worse(ctest_t *test) {
    originrule_yes user = yes_of(USER, FILL);
    CHECK_EQ_U64(test, agreed(OWNER, &user), OWNER);
}

static void expect_grid(ctest_t *test, uint32_t worst, uint32_t login, const char *const *expected) {
    static const char letters[] = ".YNAK";
    for (uint32_t content = 0; content < CONTENTS; content++) {
        for (uint32_t outside = 0; outside < OUTSIDES; outside++) {
            CHECK_EQ_U64(test, letters[may(worst, login, content, outside)], expected[content][outside]);
        }
    }
}

static void t_every_case_has_its_answer(ctest_t *test) {
    static const char *const no_login[CONTENTS] = {"NNNNN", "NNNNN", "NNNNN", "NNNNN"};
    static const char *const ours[CONTENTS] = {"YYYYY", "YYYYY", "YYYYY", "YYYYY"};
    static const char *const foreign_plan[CONTENTS] = {"AKKAA", "KKKKK", "AKKAA", "AKKAA"};
    static const char *const foreign_key[CONTENTS] = {"AYYAA", "YYYYY", "AYYAA", "AYYAA"};
    static const char *const *const rows[2][LOGINS] = {{no_login, foreign_plan, foreign_key, no_login},
                                                       {no_login, ours, ours, no_login}};
    static const uint32_t row_of_origin[ORIGINS] = {0, 1, 1, 1, 0, 0};
    for (uint32_t worst = 0; worst < ORIGINS; worst++) {
        for (uint32_t login = 0; login < LOGINS; login++) expect_grid(test, worst, login, rows[row_of_origin[worst]][login]);
    }
}

static void t_the_numbers_never_change(ctest_t *test) {
    CHECK_EQ_U64(test, OWNER * 1000 + USER * 100 + FACTORY * 10 + FOREIGN, 1234);
    CHECK_EQ_U64(test, PLAN * 10 + KEY, 12);
}

CTEST_SUITE("originrule", {"foreign_text_never_gets_a_subscription", t_foreign_text_never_gets_a_subscription},
            {"our_own_text_may_have_both_logins", t_our_own_text_may_have_both_logins},
            {"an_unknown_origin_is_foreign", t_an_unknown_origin_is_foreign},
            {"one_foreign_line_makes_the_whole_result_foreign", t_one_foreign_line_makes_the_whole_result_foreign},
            {"the_worst_is_the_larger_of_the_two", t_the_worst_is_the_larger_of_the_two},
            {"all_three_together_are_refused", t_all_three_together_are_refused},
            {"each_pair_is_allowed", t_each_pair_is_allowed},
            {"a_patch_that_is_checked_is_no_way_out", t_a_patch_that_is_checked_is_no_way_out},
            {"what_is_not_known_counts_as_there", t_what_is_not_known_counts_as_there},
            {"without_a_known_login_there_is_no_yes", t_without_a_known_login_there_is_no_yes},
            {"a_yes_to_exactly_this_text_makes_it_better", t_a_yes_to_exactly_this_text_makes_it_better},
            {"a_yes_to_another_text_changes_nothing", t_a_yes_to_another_text_changes_nothing},
            {"a_yes_without_a_digest_or_a_person_changes_nothing", t_a_yes_without_a_digest_or_a_person_changes_nothing},
            {"a_yes_never_makes_worse", t_a_yes_never_makes_worse}, {"every_case_has_its_answer", t_every_case_has_its_answer},
            {"the_numbers_never_change", t_the_numbers_never_change})
