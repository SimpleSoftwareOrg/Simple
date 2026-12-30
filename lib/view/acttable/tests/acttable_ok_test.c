#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/view/acttable/tests/acttable_kit.h"

enum { ROOM = 3 };

static acttable_row g_rows[ROOM];

static void check_one(ctest_t *test, const acttable_row *row, acttable_problem problem) {
    acttable table = {.rows = g_rows, .count = ROOM};
    acttable_fault fault;
    g_rows[0] = *acttable_kit_row(ACTTABLE_KIT_STANDING_YES);
    g_rows[1] = *row;
    g_rows[2] = *acttable_kit_row(ACTTABLE_KIT_NEW_PASSKEY);
    CHECK(test, acttable_ok(&table, &fault) == (problem == ACTTABLE_FINE));
    CHECK_EQ_U64(test, fault.problem, problem);
    CHECK_EQ_U64(test, fault.row, problem == ACTTABLE_FINE ? 0 : 1);
}

static acttable_row touch_row(uint32_t act) {
    acttable_row row = {.name = "act", .event = 50, .who = ACTTABLE_OWNER, .level = ACTTABLE_TOUCH, .act = act};
    for (uint32_t index = 0; index < ACTTABLE_RULES; index++) {
        const acttable_rule *rule = acttable_rule_at(index);
        if (rule->act != act) continue;
        row.question = rule->question;
        row.who = rule->who;
    }
    return row;
}

static void a_sound_table_is_taken(ctest_t *test) {
    acttable_fault fault;
    CHECK(test, acttable_ok(&acttable_kit_table, &fault));
    CHECK_EQ_U64(test, fault.problem, ACTTABLE_FINE);
    CHECK(test, acttable_ok(&(acttable){0}, &fault));
    for (uint32_t act = ACTS_NEW_VERSION; act <= ACTS_FAULT_WITHOUT_GUARD; act++) {
        acttable_row row = touch_row(act);
        check_one(test, &row, ACTTABLE_FINE);
    }
}

static void a_table_with_an_agent_in_a_touch_row_is_refused(ctest_t *test) {
    static const uint32_t programs[] = {ACTTABLE_AGENT, ACTTABLE_MACHINE, ACTTABLE_PROGRAMS};
    for (uint32_t act = ACTS_NEW_VERSION; act <= ACTS_FAULT_WITHOUT_GUARD; act++) {
        for (uint32_t index = 0; index < sizeof programs / sizeof programs[0]; index++) {
            acttable_row row = touch_row(act);
            row.who |= programs[index];
            check_one(test, &row, ACTTABLE_E_PROGRAM);
        }
    }
}

static void an_agent_in_a_row_of_a_question_is_refused(ctest_t *test) {
    static const acttable_kit_place places[] = {ACTTABLE_KIT_TO_MORE_PEOPLE, ACTTABLE_KIT_TO_EVERYBODY, ACTTABLE_KIT_SEND_BACK,
                                                ACTTABLE_KIT_PUBLIC_TEXT};
    for (uint32_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        acttable_row row = *acttable_kit_row(places[index]);
        row.who |= ACTTABLE_AGENT;
        check_one(test, &row, ACTTABLE_E_PROGRAM);
        row.who = ACTTABLE_MACHINE;
        check_one(test, &row, ACTTABLE_E_PROGRAM);
    }
}

static void a_release_to_all_with_level_normal_is_refused(ctest_t *test) {
    acttable_row row = *acttable_kit_row(ACTTABLE_KIT_TO_EVERYBODY);
    row.level = ACTTABLE_NORMAL;
    check_one(test, &row, ACTTABLE_E_LEVEL);
    row.act = 0;
    check_one(test, &row, ACTTABLE_E_QUESTION);
}

static void no_kind_of_act_may_have_the_level_normal(ctest_t *test) {
    for (uint32_t act = ACTS_NEW_VERSION; act <= ACTS_FAULT_WITHOUT_GUARD; act++) {
        acttable_row row = touch_row(act);
        row.level = ACTTABLE_NORMAL;
        check_one(test, &row, ACTTABLE_E_LEVEL);
        row.question = ACTTABLE_NO_QUESTION;
        check_one(test, &row, ACTTABLE_E_LEVEL);
    }
}

static void a_row_by_reach_that_lets_all_users_go_without_a_touch_is_refused(ctest_t *test) {
    acttable_row row = *acttable_kit_row(ACTTABLE_KIT_TO_MORE_PEOPLE);
    row.act = 0;
    check_one(test, &row, ACTTABLE_E_REACH);
    row.act = ACTS_DELETE;
    check_one(test, &row, ACTTABLE_E_REACH);
}

static void a_touch_names_a_known_kind_of_act(ctest_t *test) {
    acttable_row row = *acttable_kit_row(ACTTABLE_KIT_TO_EVERYBODY);
    row.act = 0;
    check_one(test, &row, ACTTABLE_E_ACT);
    row.act = ACTS_FAULT_WITHOUT_GUARD + 1;
    check_one(test, &row, ACTTABLE_E_ACT);
}

static void an_unknown_level_is_refused(ctest_t *test) {
    acttable_row row = *acttable_kit_row(ACTTABLE_KIT_LOOK);
    row.level = ACTTABLE_NO_LEVEL;
    check_one(test, &row, ACTTABLE_E_LEVEL);
    row.level = (acttable_level)(ACTTABLE_BY_REACH + 1);
    check_one(test, &row, ACTTABLE_E_LEVEL);
}

static void a_question_must_fit_its_row(ctest_t *test) {
    acttable_row row = *acttable_kit_row(ACTTABLE_KIT_TO_EVERYBODY);
    row.question = ACTTABLE_NO_QUESTION;
    check_one(test, &row, ACTTABLE_E_QUESTION);
    row.question = ACTTABLE_DELETE_FOR_GOOD;
    check_one(test, &row, ACTTABLE_E_QUESTION);
    row = *acttable_kit_row(ACTTABLE_KIT_STANDING_YES);
    row.name = "other_standing_yes";
    row.question = ACTTABLE_VERSION_FOR_ALL;
    check_one(test, &row, ACTTABLE_E_QUESTION);
    row = *acttable_kit_row(ACTTABLE_KIT_TO_MORE_PEOPLE);
    row.question = ACTTABLE_PUBLIC_TEXT;
    row.who = ACTTABLE_OWNER;
    check_one(test, &row, ACTTABLE_E_QUESTION);
    row = *acttable_kit_row(ACTTABLE_KIT_PUBLIC_TEXT);
    row.question = ACTTABLE_MONEY;
    check_one(test, &row, ACTTABLE_E_QUESTION);
}

static void a_row_of_a_question_lets_in_exactly_the_people_of_the_question(ctest_t *test) {
    static const acttable_kit_place places[] = {ACTTABLE_KIT_TO_MORE_PEOPLE, ACTTABLE_KIT_TO_EVERYBODY, ACTTABLE_KIT_SEND_BACK,
                                                ACTTABLE_KIT_PUBLIC_TEXT};
    for (uint32_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        const acttable_row *held = acttable_kit_row(places[index]);
        for (uint32_t who = 1; who <= ACTTABLE_PEOPLE; who++) {
            acttable_row row = *held;
            row.who = who;
            check_one(test, &row, who == held->who ? ACTTABLE_FINE : ACTTABLE_E_RIGHT);
        }
    }
}

static void a_table_with_the_old_people_of_live_only_for_you_is_refused(ctest_t *test) {
    acttable_row row = *acttable_kit_row(ACTTABLE_KIT_TO_MORE_PEOPLE);
    row.who = ACTTABLE_WHOSE | ACTTABLE_OWNER;
    check_one(test, &row, ACTTABLE_E_RIGHT);
    row = *acttable_kit_row(ACTTABLE_KIT_SEND_BACK);
    row.who = ACTTABLE_WHOSE | ACTTABLE_OWNER;
    check_one(test, &row, ACTTABLE_E_RIGHT);
}

static void a_row_says_what_it_is_and_who_may(ctest_t *test) {
    acttable_row row = *acttable_kit_row(ACTTABLE_KIT_LOOK);
    row.who = 0;
    check_one(test, &row, ACTTABLE_E_WHO);
    row.who = ACTTABLE_SIGNED_IN | (ACTTABLE_MACHINE << 1);
    check_one(test, &row, ACTTABLE_E_WHO);
    row = *acttable_kit_row(ACTTABLE_KIT_LOOK);
    row.event = 0;
    check_one(test, &row, ACTTABLE_E_EVENT);
    row = *acttable_kit_row(ACTTABLE_KIT_LOOK);
    row.name = "";
    check_one(test, &row, ACTTABLE_E_NAME);
    row.name = NULL;
    check_one(test, &row, ACTTABLE_E_NAME);
}

static void a_name_stands_once_and_the_second_is_named(ctest_t *test) {
    static const char again[] = "standing_yes";
    acttable_row row = *acttable_kit_row(ACTTABLE_KIT_LOOK);
    row.name = again;
    check_one(test, &row, ACTTABLE_E_TWICE);
}

static void a_count_without_rows_is_refused(ctest_t *test) {
    acttable_fault fault;
    CHECK(test, !acttable_ok(&(acttable){.count = 1}, &fault));
    CHECK_EQ_U64(test, fault.problem, ACTTABLE_E_ROWS);
}

CTEST_SUITE("acttable_ok", {"a_sound_table_is_taken", a_sound_table_is_taken},
            {"a_table_with_an_agent_in_a_touch_row_is_refused", a_table_with_an_agent_in_a_touch_row_is_refused},
            {"an_agent_in_a_row_of_a_question_is_refused", an_agent_in_a_row_of_a_question_is_refused},
            {"a_release_to_all_with_level_normal_is_refused", a_release_to_all_with_level_normal_is_refused},
            {"no_kind_of_act_may_have_the_level_normal", no_kind_of_act_may_have_the_level_normal},
            {"a_row_by_reach_that_lets_all_users_go_without_a_touch_is_refused",
             a_row_by_reach_that_lets_all_users_go_without_a_touch_is_refused},
            {"a_touch_names_a_known_kind_of_act", a_touch_names_a_known_kind_of_act},
            {"an_unknown_level_is_refused", an_unknown_level_is_refused},
            {"a_question_must_fit_its_row", a_question_must_fit_its_row},
            {"a_row_of_a_question_lets_in_exactly_the_people_of_the_question",
             a_row_of_a_question_lets_in_exactly_the_people_of_the_question},
            {"a_table_with_the_old_people_of_live_only_for_you_is_refused",
             a_table_with_the_old_people_of_live_only_for_you_is_refused},
            {"a_row_says_what_it_is_and_who_may", a_row_says_what_it_is_and_who_may},
            {"a_name_stands_once_and_the_second_is_named", a_name_stands_once_and_the_second_is_named},
            {"a_count_without_rows_is_refused", a_count_without_rows_is_refused})
