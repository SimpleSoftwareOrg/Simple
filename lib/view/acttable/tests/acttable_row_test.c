#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/view/acttable/tests/acttable_kit.h"

enum { ONE_KIND = 6 };

static void an_action_without_a_row_is_refused(ctest_t *test) {
    static const char *const names[] = {"to_every", "to_everybody_", "TO_EVERYBODY", "", NULL};
    for (uint32_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        const acttable_row *row = acttable_find(&acttable_kit_table, names[index]);
        CHECK(test, row == NULL);
        for (uint32_t asker = 0; asker < ACTTABLE_KIT_ASKERS; asker++) {
            acttable_answer answer = acttable_kit_may(row, (acttable_kit_asker)asker, ACTTABLE_A_SHARE);
            CHECK(test, acttable_kit_is(answer, ACTTABLE_NO_ROW, 0));
        }
    }
}

static void every_row_is_found_by_its_name(ctest_t *test) {
    const acttable empty = {.count = 3};
    for (uint32_t place = 0; place < ACTTABLE_KIT_ROWS; place++) {
        const acttable_row *row = acttable_kit_row((acttable_kit_place)place);
        CHECK(test, acttable_find(&acttable_kit_table, row->name) == row);
        CHECK(test, acttable_find(&empty, row->name) == NULL);
    }
}

static void a_row_without_a_name_is_never_found(ctest_t *test) {
    acttable_row rows[] = {*acttable_kit_row(ACTTABLE_KIT_LOOK), *acttable_kit_row(ACTTABLE_KIT_LOOK), *acttable_kit_row(ACTTABLE_KIT_LOOK)};
    const acttable table = {.rows = rows, .count = sizeof rows / sizeof rows[0]};
    rows[0].name = NULL;
    rows[1].name = "";
    CHECK(test, acttable_find(&table, "") == NULL);
    CHECK(test, acttable_find(&table, NULL) == NULL);
    CHECK(test, acttable_find(&table, "look") == &rows[2]);
}

static void an_unsound_row_allows_nothing(ctest_t *test) {
    acttable_row rows[] = {*acttable_kit_row(ACTTABLE_KIT_LOOK), *acttable_kit_row(ACTTABLE_KIT_TO_EVERYBODY),
                           *acttable_kit_row(ACTTABLE_KIT_PUBLIC_TEXT), *acttable_kit_row(ACTTABLE_KIT_LOOK)};
    rows[0].who = 0;
    rows[1].level = ACTTABLE_NORMAL;
    rows[2].who |= ACTTABLE_AGENT;
    rows[3].level = ACTTABLE_NO_LEVEL;
    for (uint32_t index = 0; index < sizeof rows / sizeof rows[0]; index++) {
        for (uint32_t asker = 0; asker < ACTTABLE_KIT_ASKERS; asker++) {
            acttable_answer answer = acttable_kit_may(&rows[index], (acttable_kit_asker)asker, ACTTABLE_A_SHARE);
            CHECK(test, acttable_kit_is(answer, ACTTABLE_UNSOUND_ROW, 0));
        }
    }
}

static void each_kind_of_asker_is_let_in_by_its_own_word(ctest_t *test) {
    static const uint32_t words[ONE_KIND] = {ACTTABLE_SIGNED_IN, ACTTABLE_WHOSE, ACTTABLE_OWNER,
                                             ACTTABLE_TEAM,      ACTTABLE_AGENT, ACTTABLE_MACHINE};
    static const char *const allowed[ONE_KIND] = {"yyyyynnnn", "yynnnnnnn", "nnnnynnnn", "nyynynnnn", "nnnnnynyy", "nnnnnnynn"};
    for (uint32_t word = 0; word < ONE_KIND; word++) {
        acttable_row row = *acttable_kit_row(ACTTABLE_KIT_LOOK);
        row.who = words[word];
        for (uint32_t asker = 0; asker < ACTTABLE_KIT_ASKERS; asker++) {
            acttable_answer answer = acttable_kit_may(&row, (acttable_kit_asker)asker, ACTTABLE_NO_REACH);
            CHECK_EQ_U64(test, answer.verdict, allowed[word][asker] == 'y' ? ACTTABLE_YES : ACTTABLE_NO);
            CHECK(test, (answer.reason == ACTTABLE_NO_REASON) == (allowed[word][asker] == 'y'));
        }
    }
}

static void a_row_for_programs_is_not_for_people(ctest_t *test) {
    const acttable_row *row = acttable_kit_row(ACTTABLE_KIT_ASK_FOR_IT);
    CHECK(test, acttable_kit_is(acttable_kit_may(row, ACTTABLE_KIT_OWNER, ACTTABLE_NO_REACH), ACTTABLE_NOT_FOR_PEOPLE, 0));
    CHECK(test, acttable_kit_is(acttable_kit_may(row, ACTTABLE_KIT_MACHINE, ACTTABLE_NO_REACH), ACTTABLE_NOT_FOR_PROGRAMS, 0));
    CHECK(test, acttable_kit_is(acttable_kit_may(row, ACTTABLE_KIT_AGENT, ACTTABLE_NO_REACH), ACTTABLE_NO_REASON, 0));
}

static void an_unknown_kind_of_asker_is_refused(ctest_t *test) {
    static const uint32_t kinds[] = {0, ACTS_ASKER_MACHINE + 1u, UINT32_MAX};
    acttable_row row = *acttable_kit_row(ACTTABLE_KIT_LOOK);
    row.who = ACTTABLE_PEOPLE | ACTTABLE_PROGRAMS;
    acttable_facts facts = acttable_kit_facts(ACTTABLE_KIT_MEMBER, ACTTABLE_A_SHARE);
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        acttable_asker asker = acttable_kit_who(ACTTABLE_KIT_OWNER);
        asker.kind = kinds[index];
        CHECK(test, acttable_kit_is(acttable_may(&row, &asker, &facts), ACTTABLE_UNKNOWN_ASKER, 0));
        asker.token = true;
        CHECK(test, acttable_kit_is(acttable_may(&row, &asker, &facts), ACTTABLE_UNKNOWN_ASKER, 0));
    }
}

static void a_person_without_a_number_is_not_signed_in(ctest_t *test) {
    acttable_row row = *acttable_kit_row(ACTTABLE_KIT_LOOK);
    row.who = ACTTABLE_PEOPLE;
    acttable_asker asker = {.kind = ACTS_ASKER_PERSON, .owner = true};
    acttable_facts facts = {.team = true};
    CHECK(test, acttable_kit_is(acttable_may(&row, &asker, &facts), ACTTABLE_UNKNOWN_ASKER, 0));
}

static void a_machine_with_a_token_counts_as_an_agent(ctest_t *test) {
    acttable_row row = *acttable_kit_row(ACTTABLE_KIT_LOOK);
    acttable_asker asker = {.kind = ACTS_ASKER_MACHINE, .token = true};
    acttable_facts facts = {0};
    row.who = ACTTABLE_MACHINE;
    CHECK(test, acttable_kit_is(acttable_may(&row, &asker, &facts), ACTTABLE_NOT_FOR_PROGRAMS, 0));
    row.who = ACTTABLE_AGENT;
    CHECK(test, acttable_kit_is(acttable_may(&row, &asker, &facts), ACTTABLE_NO_REASON, 0));
}

CTEST_SUITE("acttable_row", {"an_action_without_a_row_is_refused", an_action_without_a_row_is_refused},
            {"every_row_is_found_by_its_name", every_row_is_found_by_its_name},
            {"a_row_without_a_name_is_never_found", a_row_without_a_name_is_never_found},
            {"an_unsound_row_allows_nothing", an_unsound_row_allows_nothing},
            {"each_kind_of_asker_is_let_in_by_its_own_word", each_kind_of_asker_is_let_in_by_its_own_word},
            {"a_row_for_programs_is_not_for_people", a_row_for_programs_is_not_for_people},
            {"an_unknown_kind_of_asker_is_refused", an_unknown_kind_of_asker_is_refused},
            {"a_person_without_a_number_is_not_signed_in", a_person_without_a_number_is_not_signed_in},
            {"a_machine_with_a_token_counts_as_an_agent", a_machine_with_a_token_counts_as_an_agent})
