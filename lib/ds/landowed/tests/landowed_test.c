#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landowed/landowed.h"
#include "lib/ds/landowed/tests/landowed_kit.h"

enum { FOLDER = 40, CHECK = LANDOWED_KIT_CHECK, STACK = 4 };

static landowed g_table;

static const landowed_change first = {11, 1};
static const landowed_change second = {12, 1};
static const landowed_change later = {13, 1};
static const landowed_red red = {FOLDER, CHECK};
static const landowed_red reds[] = {{FOLDER, CHECK}, {FOLDER + 1, CHECK + 1}};
static const landowed_build two_reds = {&first, reds, 1, 2};

static void begin(void) {
    memset(&g_table, 0, sizeof g_table);
}

static void t_an_agreed_break_lands_and_an_unnamed_one_does_not(ctest_t *test) {
    begin();
    CHECK_EQ_U64(test, landowed_kit_name(&g_table, first, FOLDER, 1), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_agree(&g_table, first), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_may_land(&g_table, &two_reds), LANDOWED_RED_NOT_NAMED);
    CHECK_EQ_U64(test, landowed_kit_land(&g_table, 1, &two_reds), LANDOWED_RED_NOT_NAMED);
    CHECK_EQ_U64(test, g_table.row_count, 0);
    begin();
    CHECK_EQ_U64(test, landowed_kit_name(&g_table, first, FOLDER, 2), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_agree(&g_table, first), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_may_land(&g_table, &two_reds), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_land(&g_table, 1, &two_reds), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, g_table.row_count, 2);
}

static void t_a_name_without_a_yes_lands_nothing(ctest_t *test) {
    begin();
    (void)landowed_kit_name(&g_table, first, FOLDER, 2);
    CHECK_EQ_U64(test, landowed_may_land(&g_table, &two_reds), LANDOWED_RED_NOT_AGREED);
    CHECK_EQ_U64(test, landowed_kit_land(&g_table, 1, &two_reds), LANDOWED_RED_NOT_AGREED);
    CHECK_EQ_U64(test, landowed_look(&g_table, &two_reds, &red).why, LANDOWED_NOT_AGREED);
    CHECK_EQ_U64(test, landowed_look(&g_table, &two_reds, &red).change, first.change);
}

static void t_the_agreement_holds_for_one_version_only(ctest_t *test) {
    const landowed_change newer = {first.change, first.version + 1};
    begin();
    (void)landowed_kit_name(&g_table, first, FOLDER, 1);
    (void)landowed_kit_agree(&g_table, first);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 1, newer, red), LANDOWED_RED_NOT_NAMED);
    CHECK_EQ_U64(test, landowed_kit_name(&g_table, newer, FOLDER, 1), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 1, newer, red), LANDOWED_RED_NOT_AGREED);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 1, first, red), LANDOWED_RED_NOT_NAMED);
    CHECK_EQ_U64(test, landowed_kit_agree(&g_table, first), LANDOWED_NO_SUCH_OFFER);
    CHECK_EQ_U64(test, landowed_kit_agree(&g_table, newer), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 1, newer, red), LANDOWED_APPLIED);
}

static void t_only_a_change_of_the_stack_covers_a_red(ctest_t *test) {
    begin();
    (void)landowed_kit_name(&g_table, first, FOLDER, 1);
    (void)landowed_kit_agree(&g_table, first);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 1, second, red), LANDOWED_RED_NOT_NAMED);
}

static void t_the_first_agreed_change_of_a_stack_owes_the_red(ctest_t *test) {
    static const landowed_change stack[STACK] = {{10, 1}, {11, 1}, {13, 1}, {12, 1}};
    const landowed_build build = {stack, &red, STACK, 1};
    begin();
    (void)landowed_kit_name(&g_table, first, FOLDER, 1);
    (void)landowed_kit_name(&g_table, second, FOLDER, 1);
    (void)landowed_kit_name(&g_table, later, FOLDER, 1);
    (void)landowed_kit_agree(&g_table, second);
    (void)landowed_kit_agree(&g_table, later);
    CHECK_EQ_U64(test, landowed_look(&g_table, &build, &red).why, LANDOWED_AGREED);
    CHECK_EQ_U64(test, landowed_look(&g_table, &build, &red).change, later.change);
    CHECK_EQ_U64(test, landowed_kit_land(&g_table, 1, &build), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, g_table.row_count, 1);
    CHECK_EQ_U64(test, g_table.rows[0].change, later.change);
    CHECK_EQ_U64(test, g_table.offer_count, 0);
}

static void t_a_later_change_is_not_blamed_for_an_owed_check(ctest_t *test) {
    const landowed_build build = {&later, &red, 1, 1};
    landowed_answer answer;
    begin();
    CHECK_EQ_U64(test, landowed_kit_break(&g_table, 1, first, red), LANDOWED_APPLIED);
    answer = landowed_look(&g_table, &build, &red);
    CHECK_EQ_U64(test, answer.why, LANDOWED_OWED);
    CHECK_EQ_U64(test, answer.change, first.change);
    CHECK_EQ_U64(test, answer.landing, 1);
    CHECK_EQ_U64(test, landowed_may_land(&g_table, &build), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_land(&g_table, 2, &build), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, g_table.newest_landing, 2);
    CHECK_EQ_U64(test, g_table.row_count, 1);
    CHECK_EQ_U64(test, g_table.rows[0].change, first.change);
    CHECK_EQ_U64(test, g_table.rows[0].landing, 1);
    CHECK_EQ_U64(test, g_table.rows[0].since_s, LANDOWED_KIT_TIME + 1);
}

static void t_a_later_change_answers_for_every_other_red(ctest_t *test) {
    begin();
    (void)landowed_kit_break(&g_table, 1, first, red);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 2, later, (landowed_red){FOLDER, CHECK + 1}), LANDOWED_RED_NOT_NAMED);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 2, later, (landowed_red){FOLDER + 1, CHECK}), LANDOWED_RED_NOT_NAMED);
    CHECK_EQ_U64(test, g_table.newest_landing, 1);
}

static void t_a_landing_uses_up_its_own_names(ctest_t *test) {
    begin();
    (void)landowed_kit_name(&g_table, second, FOLDER + 1, 1);
    (void)landowed_kit_agree(&g_table, second);
    (void)landowed_kit_break(&g_table, 1, first, red);
    CHECK_EQ_U64(test, g_table.offer_count, 1);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 2, first, (landowed_red){FOLDER, CHECK + 1}), LANDOWED_RED_NOT_NAMED);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 2, second, reds[1]), LANDOWED_APPLIED);
}

static void t_a_change_that_is_gone_takes_only_its_own_names(ctest_t *test) {
    static const landowed_change changes[] = {{11, 1}, {12, 1}, {13, 1}};
    begin();
    for (uint32_t index = 0; index < 3; index++) {
        (void)landowed_kit_name(&g_table, changes[index], FOLDER + index, 1);
        (void)landowed_kit_agree(&g_table, changes[index]);
    }
    CHECK_EQ_U64(test, landowed_kit_gone(&g_table, second.change), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 1, second, (landowed_red){FOLDER + 1, CHECK}), LANDOWED_RED_NOT_NAMED);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 1, later, (landowed_red){FOLDER + 2, CHECK}), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, landowed_kit_land_one(&g_table, 2, first, red), LANDOWED_APPLIED);
    CHECK_EQ_U64(test, g_table.offer_count, 0);
}

CTEST_SUITE("landowed",
            {"an_agreed_break_lands_and_an_unnamed_one_does_not", t_an_agreed_break_lands_and_an_unnamed_one_does_not},
            {"a_name_without_a_yes_lands_nothing", t_a_name_without_a_yes_lands_nothing},
            {"the_agreement_holds_for_one_version_only", t_the_agreement_holds_for_one_version_only},
            {"only_a_change_of_the_stack_covers_a_red", t_only_a_change_of_the_stack_covers_a_red},
            {"the_first_agreed_change_of_a_stack_owes_the_red", t_the_first_agreed_change_of_a_stack_owes_the_red},
            {"a_later_change_is_not_blamed_for_an_owed_check", t_a_later_change_is_not_blamed_for_an_owed_check},
            {"a_later_change_answers_for_every_other_red", t_a_later_change_answers_for_every_other_red},
            {"a_landing_uses_up_its_own_names", t_a_landing_uses_up_its_own_names},
            {"a_change_that_is_gone_takes_only_its_own_names", t_a_change_that_is_gone_takes_only_its_own_names})
