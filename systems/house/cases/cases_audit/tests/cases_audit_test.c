#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_audit/tests/cases_audit_kit.h"
#include "systems/house/shared/house_access/house_access.h"

enum { PERSON = 2, OTHER = 3, CASE = 41, MORE = 10 };

static const int64_t noon_us = 1797000000000000;
static const int64_t day_us = 86400000000;
static cases_audit_book state;

static cases_viewed seen_of(uint32_t person, uint8_t outcome) {
    return (cases_viewed){.conn = 7, .person = person, .case_id = CASE, .items = 1, .action = HOUSE_CASE_GET, .outcome = outcome, .caller = 1};
}

static void many(ctest_t *test, uint32_t count, uint32_t person, uint8_t outcome) {
    cases_viewed event = seen_of(person, outcome);
    for (uint32_t index = 0; index < count; index++) CHECK(test, audit_kit_seen(&state, noon_us + index, &event));
}

static void t_an_allowed_call_is_kept_whole(ctest_t *test) {
    const cases_audit_row *row = NULL;
    memset(&state, 0, sizeof state);
    many(test, 1, PERSON, CASES_SEEN_ALLOWED);
    row = cases_audit_newest(&state, false, 0);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_I64(test, row->time_us, noon_us);
    CHECK_EQ_U64(test, row->person, PERSON);
    CHECK_EQ_U64(test, row->case_id, CASE);
    CHECK_EQ_U64(test, row->items, 1);
    CHECK_EQ_U64(test, row->action, HOUSE_CASE_GET);
    CHECK_EQ_U64(test, row->outcome, CASES_SEEN_ALLOWED);
    CHECK_EQ_U64(test, cases_audit_held(&state, true), 0);
}

static void t_after_64_refusals_in_a_day_the_rest_are_one_row(ctest_t *test) {
    const cases_audit_row *row = NULL;
    memset(&state, 0, sizeof state);
    many(test, CASES_AUDIT_SINGLE_ROWS + MORE, PERSON, CASES_SEEN_REFUSED);
    CHECK_EQ_U64(test, cases_audit_held(&state, true), CASES_AUDIT_SINGLE_ROWS + 1);
    CHECK_EQ_U64(test, state.refused, CASES_AUDIT_SINGLE_ROWS + MORE);
    row = cases_audit_newest(&state, true, 0);
    CHECK(test, row != NULL);
    if (row == NULL) return;
    CHECK_EQ_U64(test, row->rest, CASES_AUDIT_REST);
    CHECK_EQ_U64(test, row->calls, MORE);
    CHECK_EQ_I64(test, row->first_us, noon_us + CASES_AUDIT_SINGLE_ROWS);
    CHECK_EQ_I64(test, row->time_us, noon_us + CASES_AUDIT_SINGLE_ROWS + MORE - 1);
    many(test, 1, OTHER, CASES_SEEN_NOT_FOUND);
    CHECK_EQ_U64(test, cases_audit_held(&state, true), CASES_AUDIT_SINGLE_ROWS + 2);
}

static void t_a_new_day_starts_with_single_rows_again(ctest_t *test) {
    cases_viewed event = seen_of(PERSON, CASES_SEEN_INVALID);
    const cases_audit_row *row = NULL;
    memset(&state, 0, sizeof state);
    many(test, CASES_AUDIT_SINGLE_ROWS + 1, PERSON, CASES_SEEN_INVALID);
    CHECK(test, audit_kit_seen(&state, noon_us + day_us, &event));
    row = cases_audit_newest(&state, true, 0);
    CHECK(test, row != NULL && row->rest == CASES_AUDIT_SINGLE);
}

static void t_refusals_never_push_out_an_allowed_call(ctest_t *test) {
    cases_viewed event = seen_of(PERSON, CASES_SEEN_REFUSED);
    memset(&state, 0, sizeof state);
    many(test, 1, OTHER, CASES_SEEN_ALLOWED);
    for (uint32_t person = 1; person <= 3u * CASES_AUDIT_REFUSED_ROWS; person++) {
        event.person = person;
        CHECK(test, audit_kit_seen(&state, noon_us, &event));
    }
    CHECK_EQ_U64(test, cases_audit_held(&state, true), CASES_AUDIT_REFUSED_ROWS);
    CHECK_EQ_U64(test, cases_audit_newest(&state, true, 0)->person, 3u * CASES_AUDIT_REFUSED_ROWS);
    CHECK_EQ_U64(test, cases_audit_held(&state, false), 1);
    CHECK(test, audit_kit_sound(&state));
}

static void t_the_allowed_window_keeps_the_newest_8192(ctest_t *test) {
    memset(&state, 0, sizeof state);
    many(test, CASES_AUDIT_ALLOWED_ROWS + MORE, PERSON, CASES_SEEN_ALLOWED);
    CHECK_EQ_U64(test, cases_audit_held(&state, false), CASES_AUDIT_ALLOWED_ROWS);
    CHECK_EQ_I64(test, cases_audit_newest(&state, false, 0)->time_us, noon_us + CASES_AUDIT_ALLOWED_ROWS + MORE - 1);
    CHECK_EQ_I64(test, cases_audit_newest(&state, false, CASES_AUDIT_ALLOWED_ROWS - 1)->time_us, noon_us + MORE);
    CHECK(test, cases_audit_newest(&state, false, CASES_AUDIT_ALLOWED_ROWS) == NULL);
    CHECK_EQ_U64(test, cases_audit_older_calls(&state, false), MORE);
}

static void t_a_busy_case_that_pushes_out_another_shows_in_its_count(ctest_t *test) {
    cases_viewed quiet = seen_of(PERSON, CASES_SEEN_ALLOWED);
    quiet.case_id = CASE + 1;
    memset(&state, 0, sizeof state);
    for (uint32_t index = 0; index < 3u; index++) CHECK(test, audit_kit_seen(&state, noon_us, &quiet));
    many(test, CASES_AUDIT_ALLOWED_ROWS - 1u, PERSON, CASES_SEEN_ALLOWED);
    CHECK_EQ_U64(test, cases_audit_older_calls(&state, false), 2);
    CHECK_EQ_U64(test, cases_audit_older_of(&state, CASE + 1), 2);
    CHECK_EQ_U64(test, cases_audit_older_of(&state, CASE), 0);
}

static void t_refused_calls_that_leave_the_window_are_counted(ctest_t *test) {
    cases_viewed event = seen_of(PERSON, CASES_SEEN_REFUSED);
    memset(&state, 0, sizeof state);
    many(test, CASES_AUDIT_SINGLE_ROWS + MORE, OTHER, CASES_SEEN_REFUSED);
    for (uint32_t person = 1; person <= CASES_AUDIT_REFUSED_ROWS; person++) {
        event.person = person + OTHER;
        CHECK(test, audit_kit_seen(&state, noon_us, &event));
    }
    CHECK_EQ_U64(test, cases_audit_older_calls(&state, true), CASES_AUDIT_SINGLE_ROWS + MORE);
}

static void t_a_want_filters_by_person_case_and_day(ctest_t *test) {
    cases_audit_row row = {.time_us = noon_us, .first_us = noon_us, .person = PERSON, .case_id = CASE, .calls = 1};
    cases_audit_row rest = {.time_us = noon_us, .first_us = noon_us, .person = PERSON, .calls = MORE, .rest = CASES_AUDIT_REST};
    int32_t today = cases_audit_day(noon_us);
    row.day = today;
    rest.day = today;
    CHECK(test, cases_audit_matches(&row, &(cases_audit_want){.case_id = CASE, .person = PERSON}));
    CHECK(test, !cases_audit_matches(&row, &(cases_audit_want){.case_id = CASE + 1}));
    CHECK(test, !cases_audit_matches(&row, &(cases_audit_want){.person = OTHER}));
    CHECK(test, !cases_audit_matches(&row, &(cases_audit_want){.profile = 5}));
    CHECK(test, cases_audit_matches(&row, &(cases_audit_want){.from = today, .until = today, .has_from = true, .has_until = true}));
    CHECK(test, !cases_audit_matches(&row, &(cases_audit_want){.from = today + 1, .has_from = true}));
    CHECK(test, !cases_audit_matches(&row, &(cases_audit_want){.until = today - 1, .has_until = true}));
    CHECK(test, cases_audit_matches(&rest, &(cases_audit_want){.case_id = CASE + 1}));
    CHECK(test, !cases_audit_matches(&rest, &(cases_audit_want){.person = OTHER}));
}

static void t_a_refused_step_is_counted(ctest_t *test) {
    ev_step_refused event = {.at_seq = 1};
    ev_head head = {.len = sizeof event, .kind = EV_KIND_STEP_REFUSED, .seq = 1, .time_us = noon_us};
    memset(&state, 0, sizeof state);
    CHECK(test, audit_kit_fold(&state, &head, &event));
    CHECK_EQ_U64(test, state.steps_refused, 1);
}

static const cases_media_seen file_rows[] = {
    {.owner_kind = CASES_OWNER_ARTICLE, .act = CASES_MEDIA_GET, .why = CASES_WHY_ALLOWED},
    {.owner_kind = CASES_OWNER_CASE, .act = CASES_MEDIA_GET, .why = CASES_WHY_ALLOWED},
    {.owner_kind = CASES_OWNER_ARTICLE, .act = CASES_MEDIA_STORE, .why = CASES_WHY_ALLOWED},
    {.owner_kind = CASES_OWNER_ARTICLE, .act = CASES_MEDIA_GET, .why = CASES_WHY_NO_ACCESS},
    {.owner_kind = CASES_OWNER_ARTICLE, .act = CASES_MEDIA_GET, .why = CASES_WHY_ERASED},
};

static void t_only_an_allowed_view_of_an_article_file_is_left_out(ctest_t *test) {
    static const uint32_t allowed[] = {0, 1, 2, 2, 2};
    static const uint32_t refused[] = {0, 0, 0, 1, 2};
    memset(&state, 0, sizeof state);
    for (uint32_t index = 0; index < sizeof file_rows / sizeof file_rows[0]; index++) {
        cases_media_seen event = file_rows[index];
        ev_head head = {.len = sizeof event, .kind = CASES_MEDIA_SEEN, .seq = 1, .time_us = noon_us};
        event.person = PERSON;
        event.media = 70;
        event.owner = CASE;
        CHECK(test, audit_kit_fold(&state, &head, &event));
        CHECK_EQ_U64(test, cases_audit_held(&state, false), allowed[index]);
        CHECK_EQ_U64(test, cases_audit_held(&state, true), refused[index]);
    }
    CHECK_EQ_U64(test, cases_audit_newest(&state, false, 1)->case_id, CASE);
    CHECK_EQ_U64(test, cases_audit_newest(&state, false, 0)->case_id, 0);
    CHECK_EQ_U64(test, cases_audit_newest(&state, true, 0)->case_id, 0);
    CHECK_EQ_U64(test, cases_audit_newest(&state, true, 0)->media, 70);
}

CTEST_SUITE("cases_audit", {"an_allowed_call_is_kept_whole", t_an_allowed_call_is_kept_whole},
            {"after_64_refusals_in_a_day_the_rest_are_one_row", t_after_64_refusals_in_a_day_the_rest_are_one_row},
            {"a_new_day_starts_with_single_rows_again", t_a_new_day_starts_with_single_rows_again},
            {"refusals_never_push_out_an_allowed_call", t_refusals_never_push_out_an_allowed_call},
            {"the_allowed_window_keeps_the_newest_8192", t_the_allowed_window_keeps_the_newest_8192},
            {"a_busy_case_that_pushes_out_another_shows_in_its_count", t_a_busy_case_that_pushes_out_another_shows_in_its_count},
            {"refused_calls_that_leave_the_window_are_counted", t_refused_calls_that_leave_the_window_are_counted},
            {"a_want_filters_by_person_case_and_day", t_a_want_filters_by_person_case_and_day},
            {"only_an_allowed_view_of_an_article_file_is_left_out", t_only_an_allowed_view_of_an_article_file_is_left_out},
            {"a_refused_step_is_counted", t_a_refused_step_is_counted})
