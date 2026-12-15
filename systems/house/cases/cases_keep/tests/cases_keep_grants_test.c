#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"

static cases_keep_state state;

static void reset(void) {
    memset(&state, 0, sizeof state);
    cases_kit_at(cases_kit_time_us);
    cases_kit_open(&state, 7, "Seven", "");
    cases_kit_open(&state, 8, "Eight", "");
}

static void t_a_grant_is_kept_with_its_level_and_end_day(ctest_t *test) {
    const cases_keep_grant *grant = NULL;
    reset();
    cases_kit_grant_until(&state, 7, 3, 20900);
    grant = cases_keep_grant_of(&state.book, 7, 3);
    CHECK(test, grant != NULL && grant->level == 1u && grant->end_day == 20900);
    CHECK(test, cases_keep_grant_of(&state.book, 8, 3) == NULL);
    cases_kit_grant(&state, 7, 3, CASES_LEVEL_CONTRIBUTE);
    grant = cases_keep_grant_of(&state.book, 7, 3);
    CHECK(test, grant != NULL && grant->level == 2u && grant->end_day == 0);
    CHECK_EQ_U64(test, state.book.grant_count, 1);
    CHECK_EQ_U64(test, cases_keep_case_grants(&state.book, 7), 1);
    CHECK_EQ_U64(test, state.book.unapplied, 0);
}

static void t_a_revoke_removes_the_grant_and_keeps_the_order(ctest_t *test) {
    reset();
    cases_kit_grant(&state, 7, 3, CASES_LEVEL_VIEW);
    cases_kit_grant(&state, 7, 4, CASES_LEVEL_VIEW);
    cases_kit_grant(&state, 8, 5, CASES_LEVEL_VIEW);
    cases_kit_grant(&state, 7, 3, CASES_LEVEL_REVOKED);
    CHECK(test, cases_keep_grant_of(&state.book, 7, 3) == NULL);
    CHECK_EQ_U64(test, state.book.grant_count, 2);
    CHECK_EQ_U64(test, state.book.grants[0].person, 4);
    CHECK_EQ_U64(test, state.book.grants[1].person, 5);
    CHECK_EQ_U64(test, state.book.grants[2].person, 0);
    cases_kit_grant(&state, 7, 3, CASES_LEVEL_REVOKED);
    CHECK_EQ_U64(test, state.book.unapplied, 1);
    CHECK(test, cases_kit_sound(&state));
}

static void t_a_case_holds_16_grants_and_refuses_a_17th_but_takes_a_regrant(ctest_t *test) {
    reset();
    for (uint32_t person = 1; person <= 17; person++) cases_kit_grant(&state, 7, person, CASES_LEVEL_VIEW);
    CHECK_EQ_U64(test, cases_keep_case_grants(&state.book, 7), 16);
    CHECK(test, cases_keep_grant_of(&state.book, 7, 17) == NULL);
    CHECK_EQ_U64(test, state.book.unapplied, 1);
    cases_kit_grant(&state, 7, 16, CASES_LEVEL_CONTRIBUTE);
    CHECK_EQ_U64(test, cases_keep_grant_of(&state.book, 7, 16)->level, 2);
    CHECK_EQ_U64(test, state.book.unapplied, 1);
    cases_kit_grant(&state, 8, 17, CASES_LEVEL_VIEW);
    CHECK(test, cases_keep_grant_of(&state.book, 8, 17) != NULL);
}

static void t_the_book_holds_512_grants_and_refuses_the_next(ctest_t *test) {
    reset();
    for (uint32_t index = 0; index < 33; index++) cases_kit_open(&state, 100 + index, "T", "");
    for (uint32_t index = 0; index < 513; index++) cases_kit_grant(&state, 100 + index / 16, 1 + index % 16, 1);
    CHECK_EQ_U64(test, state.book.grant_count, 512);
    CHECK_EQ_U64(test, state.book.unapplied, 1);
    CHECK(test, cases_keep_grant_of(&state.book, 131, 16) != NULL);
    CHECK(test, cases_keep_grant_of(&state.book, 132, 1) == NULL);
    CHECK(test, cases_kit_sound(&state));
}

static void t_grants_to_missing_or_erased_cases_or_bad_values_are_unapplied(ctest_t *test) {
    cases_access_set bad[] = {
        {.case_id = 99, .person = 3, .editor = 1, .level = 1},
        {.case_id = 7, .person = 0, .editor = 1, .level = 1},
        {.case_id = 7, .person = 3, .editor = 0, .level = 1},
        {.case_id = 7, .person = 3, .editor = 1, .level = 3},
        {.case_id = 7, .person = 3, .editor = 1, .level = 1, .end_day = 10956},
        {.case_id = 7, .person = 3, .editor = 1, .level = 1, .end_day = 47482},
        {.case_id = 8, .person = 3, .editor = 1, .level = 1},
    };
    reset();
    cases_kit_erase(&state, 8);
    for (uint32_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        cases_kit_fold(&state, CASES_ACCESS_SET, &bad[index], sizeof bad[index]);
    }
    CHECK_EQ_U64(test, state.book.grant_count, 0);
    CHECK_EQ_U64(test, state.book.unapplied, 7);
}

static void t_an_erase_drops_the_grants_of_the_case(ctest_t *test) {
    reset();
    cases_kit_grant(&state, 7, 3, CASES_LEVEL_VIEW);
    cases_kit_grant(&state, 8, 3, CASES_LEVEL_VIEW);
    cases_kit_grant(&state, 7, 4, CASES_LEVEL_VIEW);
    cases_kit_erase(&state, 7);
    CHECK_EQ_U64(test, state.book.grant_count, 1);
    CHECK(test, cases_keep_grant_of(&state.book, 8, 3) != NULL);
    CHECK(test, cases_kit_sound(&state));
}

static void t_an_email_change_or_removal_drops_every_grant_of_the_person(ctest_t *test) {
    reset();
    cases_kit_grant(&state, 7, 3, CASES_LEVEL_VIEW);
    cases_kit_grant(&state, 8, 3, CASES_LEVEL_CONTRIBUTE);
    cases_kit_grant(&state, 7, 4, CASES_LEVEL_VIEW);
    cases_kit_grant(&state, 8, 5, CASES_LEVEL_VIEW);
    cases_kit_person_gone(&state, 3, false);
    CHECK_EQ_U64(test, state.book.grant_count, 2);
    CHECK(test, cases_keep_grant_of(&state.book, 7, 3) == NULL && cases_keep_grant_of(&state.book, 8, 3) == NULL);
    cases_kit_person_gone(&state, 4, true);
    CHECK_EQ_U64(test, state.book.grant_count, 1);
    CHECK(test, cases_keep_grant_of(&state.book, 8, 5) != NULL);
    cases_kit_person_gone(&state, 0, true);
    CHECK_EQ_U64(test, state.book.grant_count, 1);
    CHECK_EQ_U64(test, state.book.unapplied, 0);
}

static void t_a_stored_grant_count_past_the_cap_reads_as_the_cap(ctest_t *test) {
    reset();
    state.book.grant_count = UINT32_MAX;
    state.book.count = UINT32_MAX;
    CHECK_EQ_U64(test, cases_keep_grant_count(&state.book), 512);
    CHECK_EQ_U64(test, cases_keep_count(&state.book), 1024);
    cases_kit_grant(&state, 7, 3, CASES_LEVEL_VIEW);
    CHECK_EQ_U64(test, state.book.unapplied, 1);
    cases_kit_person_gone(&state, 3, true);
    CHECK_EQ_U64(test, cases_keep_grant_count(&state.book), 512);
}

CTEST_SUITE("cases_keep_grants", {"a_grant_is_kept_with_its_level_and_end_day", t_a_grant_is_kept_with_its_level_and_end_day},
            {"a_revoke_removes_the_grant_and_keeps_the_order", t_a_revoke_removes_the_grant_and_keeps_the_order},
            {"a_case_holds_16_grants_and_refuses_a_17th_but_takes_a_regrant",
             t_a_case_holds_16_grants_and_refuses_a_17th_but_takes_a_regrant},
            {"the_book_holds_512_grants_and_refuses_the_next", t_the_book_holds_512_grants_and_refuses_the_next},
            {"grants_to_missing_or_erased_cases_or_bad_values_are_unapplied",
             t_grants_to_missing_or_erased_cases_or_bad_values_are_unapplied},
            {"an_erase_drops_the_grants_of_the_case", t_an_erase_drops_the_grants_of_the_case},
            {"an_email_change_or_removal_drops_every_grant_of_the_person",
             t_an_email_change_or_removal_drops_every_grant_of_the_person},
            {"a_stored_grant_count_past_the_cap_reads_as_the_cap", t_a_stored_grant_count_past_the_cap_reads_as_the_cap})
