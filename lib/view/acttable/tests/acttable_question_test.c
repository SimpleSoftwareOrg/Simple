#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/acttable/tests/acttable_kit.h"

enum { KINDS_OF_ACT = 65536, WHYS = 5 };

typedef struct question_line {
    acttable_question question;
    uint32_t act;
    const acttable_kit_wanted *wanted;
} question_line;

static const question_line g_lines[ACTTABLE_RULES] = {
    {ACTTABLE_MONEY, ACTS_MONEY_LIMIT, &acttable_kit_whose_or_owner},
    {ACTTABLE_VERSION_FOR_ALL, ACTS_NEW_VERSION, &acttable_kit_team},
    {ACTTABLE_LIVE_ONLY_FOR_YOU, 0, &acttable_kit_whose_team_or_owner},
    {ACTTABLE_DELETE_FOR_GOOD, ACTS_DELETE, &acttable_kit_owner},
    {ACTTABLE_KEY_RIGHT_MACHINE, ACTS_KEY, &acttable_kit_owner},
    {ACTTABLE_KEY_RIGHT_MACHINE, ACTS_MACHINE_IN, &acttable_kit_owner},
    {ACTTABLE_KEY_RIGHT_MACHINE, ACTS_MACHINE_OUT, &acttable_kit_owner},
    {ACTTABLE_KEY_RIGHT_MACHINE, ACTS_NEW_OWNER, &acttable_kit_owner},
    {ACTTABLE_KEY_RIGHT_MACHINE, ACTS_NEW_PASSKEY, &acttable_kit_whose},
    {ACTTABLE_KEY_RIGHT_MACHINE, ACTS_PAPER_OPENER, &acttable_kit_owner},
    {ACTTABLE_KEY_RIGHT_MACHINE, ACTS_INTO_TEAM, &acttable_kit_owner},
    {ACTTABLE_PUBLIC_TEXT, 0, &acttable_kit_owner},
    {ACTTABLE_FAULT_WITHOUT_GUARD, ACTS_FAULT_WITHOUT_GUARD, &acttable_kit_owner},
};

static const ev_field *kind_field(void) {
    for (uint32_t index = 0; index < acts_asked_entry.field_count; index++) {
        if (strcmp(acts_asked_entry.fields[index].name, "kind") == 0) return &acts_asked_entry.fields[index];
    }
    return NULL;
}

static bool kind_of_the_catalog(uint32_t act) {
    const ev_field *field = kind_field();
    return field != NULL && field->bounded && act >= field->low && act <= field->high;
}

static void each_question_has_its_act_its_touch_and_its_people(ctest_t *test) {
    for (uint32_t index = 0; index < ACTTABLE_RULES; index++) {
        const question_line *line = &g_lines[index];
        const acttable_rule *rule = acttable_rule_of(line->question, line->act);
        CHECK(test, rule != NULL && rule == acttable_rule_at(index));
        if (rule == NULL) return;
        CHECK_EQ_U64(test, rule->question, line->question);
        CHECK_EQ_U64(test, rule->act, line->act);
        for (uint32_t asker = 0; asker < ACTTABLE_KIT_ASKERS; asker++) {
            acttable_answer answer = acttable_kit_question(rule, (acttable_kit_asker)asker, ACTTABLE_A_SHARE);
            CHECK(test, acttable_kit_is(answer, line->wanted->reasons[asker], line->act));
        }
    }
    CHECK(test, acttable_rule_at(ACTTABLE_RULES) == NULL && acttable_rule_at(UINT32_MAX) == NULL);
}

static uint32_t rules_for(acttable_question question) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < ACTTABLE_RULES; index++) found += acttable_rule_at(index)->question == question ? 1u : 0u;
    return found;
}

static void every_kind_of_question_has_a_row(ctest_t *test) {
    for (uint32_t question = ACTTABLE_MONEY; question <= ACTTABLE_FAULT_WITHOUT_GUARD; question++) {
        CHECK_EQ_U64(test, rules_for((acttable_question)question), question == ACTTABLE_KEY_RIGHT_MACHINE ? 7 : 1);
    }
}

static void a_question_without_a_row_is_never_answered_with_yes(ctest_t *test) {
    static const acttable_rule strangers[] = {
        {.question = ACTTABLE_NO_QUESTION},
        {.question = (acttable_question)(ACTTABLE_FAULT_WITHOUT_GUARD + 1)},
        {.question = ACTTABLE_NO_QUESTION, .act = ACTS_STANDING_YES},
        {.question = ACTTABLE_KEY_RIGHT_MACHINE},
        {.question = ACTTABLE_KEY_RIGHT_MACHINE, .act = ACTS_NEW_VERSION},
        {.question = ACTTABLE_MONEY},
        {.question = ACTTABLE_PUBLIC_TEXT, .act = ACTS_DELETE},
        {.question = ACTTABLE_FAULT_WITHOUT_GUARD},
        {.question = ACTTABLE_FAULT_WITHOUT_GUARD, .act = ACTS_DELETE},
        {.question = ACTTABLE_DELETE_FOR_GOOD, .act = ACTS_FAULT_WITHOUT_GUARD},
    };
    for (uint32_t index = 0; index < sizeof strangers / sizeof strangers[0]; index++) {
        for (uint32_t asker = 0; asker < ACTTABLE_KIT_ASKERS; asker++) {
            acttable_answer answer = acttable_kit_question(&strangers[index], (acttable_kit_asker)asker, ACTTABLE_A_SHARE);
            CHECK(test, acttable_kit_is(answer, ACTTABLE_NO_ROW, 0));
        }
    }
}

static void every_kind_of_act_but_the_standing_yes_belongs_to_a_question(ctest_t *test) {
    for (uint32_t act = 1; act < KINDS_OF_ACT; act++) {
        uint32_t found = 0;
        for (uint32_t index = 0; index < ACTTABLE_RULES; index++) found += acttable_rule_at(index)->act == act ? 1u : 0u;
        CHECK_EQ_U64(test, found, kind_of_the_catalog(act) && act != ACTS_STANDING_YES ? 1 : 0);
    }
}

static void every_kind_of_the_catalog_has_a_level(ctest_t *test) {
    CHECK(test, kind_of_the_catalog(ACTS_NEW_VERSION) && kind_of_the_catalog(ACTS_FAULT_WITHOUT_GUARD));
    for (uint32_t act = 0; act < KINDS_OF_ACT; act++) {
        CHECK_EQ_U64(test, acttable_level_of(act), kind_of_the_catalog(act) ? ACTTABLE_TOUCH : ACTTABLE_NO_LEVEL);
    }
    CHECK_EQ_U64(test, acttable_level_of(UINT32_MAX), ACTTABLE_NO_LEVEL);
}

static void live_only_for_you_never_reaches_all_without_a_touch(ctest_t *test) {
    const acttable_rule *rule = acttable_rule_of(ACTTABLE_LIVE_ONLY_FOR_YOU, 0);
    for (uint32_t asker = 0; asker < ACTTABLE_KIT_ASKERS; asker++) {
        acttable_answer all = acttable_kit_question(rule, (acttable_kit_asker)asker, ACTTABLE_ALL_USERS);
        CHECK(test, acttable_kit_is(all, acttable_kit_team.reasons[asker], ACTS_NEW_VERSION));
        acttable_answer unknown = acttable_kit_question(rule, (acttable_kit_asker)asker, ACTTABLE_NO_REACH);
        CHECK(test, acttable_kit_is(unknown, ACTTABLE_UNKNOWN_REACH, 0));
    }
}

static void a_public_text_needs_an_owner_and_no_touch(ctest_t *test) {
    const acttable_row *row = acttable_kit_row(ACTTABLE_KIT_PUBLIC_TEXT);
    for (uint32_t asker = 0; asker < ACTTABLE_KIT_ASKERS; asker++) {
        acttable_answer answer = acttable_kit_may(row, (acttable_kit_asker)asker, ACTTABLE_NO_REACH);
        CHECK(test, acttable_kit_is(answer, acttable_kit_owner.reasons[asker], 0));
    }
}

static void a_standing_yes_covers_a_version_for_all_and_nothing_else(ctest_t *test) {
    for (uint32_t question = 0; question <= ACTTABLE_FAULT_WITHOUT_GUARD + 1u; question++) {
        for (uint32_t why = 0; why < WHYS; why++) {
            bool covered = question == ACTTABLE_VERSION_FOR_ALL && why == ACTTABLE_PLAN_ASKS;
            CHECK(test, acttable_standing_may((acttable_question)question, (acttable_why)why) == covered);
        }
    }
}

static void a_fault_without_its_guard_needs_an_owner(ctest_t *test) {
    const acttable_rule asked = {.question = ACTTABLE_FAULT_WITHOUT_GUARD, .act = ACTS_FAULT_WITHOUT_GUARD};
    const acttable_row *row = acttable_kit_row(ACTTABLE_KIT_WITHOUT_GUARD);
    for (uint32_t asker = 0; asker < ACTTABLE_KIT_ASKERS; asker++) {
        acttable_answer answer = acttable_kit_question(&asked, (acttable_kit_asker)asker, ACTTABLE_NO_REACH);
        CHECK(test, acttable_kit_is(answer, acttable_kit_owner.reasons[asker], ACTS_FAULT_WITHOUT_GUARD));
        answer = acttable_kit_may(row, (acttable_kit_asker)asker, ACTTABLE_NO_REACH);
        CHECK(test, acttable_kit_is(answer, acttable_kit_owner.reasons[asker], ACTS_FAULT_WITHOUT_GUARD));
    }
}

static void a_standing_yes_never_covers_it(ctest_t *test) {
    for (uint32_t why = 0; why < WHYS; why++) {
        CHECK(test, !acttable_standing_may(ACTTABLE_FAULT_WITHOUT_GUARD, (acttable_why)why));
    }
}

CTEST_SUITE("acttable_question",
            {"each_question_has_its_act_its_touch_and_its_people", each_question_has_its_act_its_touch_and_its_people},
            {"every_kind_of_question_has_a_row", every_kind_of_question_has_a_row},
            {"a_question_without_a_row_is_never_answered_with_yes", a_question_without_a_row_is_never_answered_with_yes},
            {"every_kind_of_act_but_the_standing_yes_belongs_to_a_question", every_kind_of_act_but_the_standing_yes_belongs_to_a_question},
            {"every_kind_of_the_catalog_has_a_level", every_kind_of_the_catalog_has_a_level},
            {"live_only_for_you_never_reaches_all_without_a_touch", live_only_for_you_never_reaches_all_without_a_touch},
            {"a_public_text_needs_an_owner_and_no_touch", a_public_text_needs_an_owner_and_no_touch},
            {"a_standing_yes_covers_a_version_for_all_and_nothing_else", a_standing_yes_covers_a_version_for_all_and_nothing_else},
            {"a_fault_without_its_guard_needs_an_owner", a_fault_without_its_guard_needs_an_owner},
            {"a_standing_yes_never_covers_it", a_standing_yes_never_covers_it})
