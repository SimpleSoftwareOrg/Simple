#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/landing/landing_seats.h"

enum { PROJECT = 3, OTHER = 4, CHANGE = 57, LANDING = 412 };

static intake_book book;

static intake_change *begin(void) {
    intake_change *row = &book.changes[7];
    memset(&book, 0, sizeof book);
    book.projects[1] = (intake_latest){.project = PROJECT, .landing = LANDING};
    book.projects[2] = (intake_latest){.project = OTHER, .landing = LANDING, .open = 99};
    row->offer = (intake_offer){.change = CHANGE, .version = 1, .project = PROJECT};
    row->seat = 5;
    row->yes.reader_count = 1;
    row->trial = (intake_trial){.tried_on = LANDING, .result = LANDING_FITTED_FITS, .protected = LANDING_GUARD_NOBODY};
    return row;
}

static void t_a_change_with_all_it_needs_may_land(ctest_t *test) {
    const intake_change *row = begin();
    CHECK(test, intake_find(&book, CHANGE) == row);
    CHECK(test, intake_find(&book, 0) == NULL);
    CHECK(test, intake_may_land(&book, CHANGE));
    CHECK(test, !intake_may_land(&book, CHANGE + 1));
}

static void t_one_thing_missing_and_it_may_not(ctest_t *test) {
    begin()->seat = 0;
    CHECK(test, !intake_may_land(&book, CHANGE));
    begin()->goes.why = LANDING_LEFT_RED;
    CHECK(test, !intake_may_land(&book, CHANGE));
    begin()->held_why = LANDING_HELD_OWNER;
    CHECK(test, !intake_may_land(&book, CHANGE));
    begin()->offer.project = OTHER;
    CHECK(test, !intake_may_land(&book, CHANGE));
    begin()->yes.reader_count = 0;
    CHECK(test, !intake_may_land(&book, CHANGE));
    begin()->trial.result = LANDING_FITTED_FITS + 1;
    CHECK(test, !intake_may_land(&book, CHANGE));
    begin()->trial.tried_on = LANDING - 1;
    CHECK(test, !intake_may_land(&book, CHANGE));
}

static void t_a_sealed_file_needs_more(ctest_t *test) {
    begin()->trial.protected = LANDING_GUARD_TWO_READERS;
    CHECK(test, !intake_may_land(&book, CHANGE));
    book.changes[7].yes.reader_count = 2;
    CHECK(test, intake_may_land(&book, CHANGE));
    begin()->trial.protected = LANDING_GUARD_NOT_KNOWN;
    book.changes[7].yes.reader_count = 2;
    CHECK_EQ_U64(test, intake_missing(&book.changes[7]), INTAKE_MISSES_AN_OWNER);
    book.changes[7].yes.owner = INTAKE_AUTHOR_OWNS;
    CHECK(test, intake_may_land(&book, CHANGE));
    book.changes[7].yes.reader_count = 1;
    CHECK(test, !intake_may_land(&book, CHANGE));
}

static void t_the_newest_end_of_a_change_counts(ctest_t *test) {
    (void)begin();
    book.past[2] = (intake_past){.offer = {.change = CHANGE}, .stamp = 8, .end = INTAKE_WENT_BACK};
    book.past[1] = (intake_past){.offer = {.change = CHANGE}, .stamp = 9, .end = INTAKE_HAS_LANDED};
    CHECK(test, intake_find_past(&book, CHANGE) == &book.past[1]);
    CHECK(test, intake_find_past(&book, CHANGE + 1) == NULL);
}

static void fails_of(uint32_t place, uint32_t project, uint8_t failures) {
    book.changes[place].offer.change = place;
    book.changes[place].offer.project = project;
    book.changes[place].trial.failures = failures;
}

static void t_a_silence_belongs_to_one_project(ctest_t *test) {
    (void)begin();
    CHECK_EQ_U64(test, intake_unanswered(&book, PROJECT), 0);
    fails_of(9, PROJECT, 2);
    fails_of(8, PROJECT, 1);
    fails_of(10, OTHER, 8);
    CHECK_EQ_U64(test, intake_unanswered(&book, PROJECT), 2);
    CHECK_EQ_U64(test, intake_is_silent(&book, PROJECT), false);
    CHECK_EQ_U64(test, intake_is_silent(&book, OTHER), true);
    fails_of(9, PROJECT, INTAKE_FAILURES_MOST);
    CHECK_EQ_U64(test, intake_is_silent(&book, PROJECT), true);
    book.changes[9].trial.others_answer = 1;
    CHECK_EQ_U64(test, intake_unanswered(&book, PROJECT), 1);
    fails_of(0, 0, 7);
    CHECK_EQ_U64(test, intake_unanswered(&book, 0), 0);
}

static void t_who_waits_for_a_yes_is_not_silent(ctest_t *test) {
    (void)begin();
    fails_of(9, PROJECT, INTAKE_FAILURES_MOST);
    intake_change *row = &book.changes[9];
    row->trial.result = LANDING_FITTED_FITS;
    row->trial.protected = LANDING_GUARD_NOBODY;
    row->yes.reader_count = 0;
    row->seat = 0;
    CHECK_EQ_U64(test, intake_unanswered(&book, PROJECT), 0);
    row->seat = 5;
    CHECK_EQ_U64(test, intake_unanswered(&book, PROJECT), INTAKE_FAILURES_MOST);
    row->seat = 0;
    row->yes.reader_count = 1;
    CHECK_EQ_U64(test, intake_unanswered(&book, PROJECT), INTAKE_FAILURES_MOST);
    row->yes.reader_count = 0;
    row->trial.result = LANDING_FITTED_NOT_LATEST;
    CHECK_EQ_U64(test, intake_unanswered(&book, PROJECT), INTAKE_FAILURES_MOST);
}

static void t_who_fits_the_latest_of_now_is_not_silent(ctest_t *test) {
    (void)begin();
    fails_of(9, PROJECT, INTAKE_FAILURES_MOST);
    intake_change *row = &book.changes[9];
    row->trial.result = LANDING_FITTED_FITS;
    row->seat = 5;
    row->trial.tried_on = intake_landing_of(&book, row) + 1;
    CHECK_EQ_U64(test, intake_unanswered(&book, PROJECT), INTAKE_FAILURES_MOST);
    row->trial.tried_on = intake_landing_of(&book, row);
    CHECK_EQ_U64(test, intake_unanswered(&book, PROJECT), 0);
}

CTEST_SUITE("landing_seats", {"who_fits_the_latest_of_now_is_not_silent", t_who_fits_the_latest_of_now_is_not_silent},
            {"a_change_with_all_it_needs_may_land", t_a_change_with_all_it_needs_may_land},
            {"one_thing_missing_and_it_may_not", t_one_thing_missing_and_it_may_not},
            {"a_sealed_file_needs_more", t_a_sealed_file_needs_more},
            {"the_newest_end_of_a_change_counts", t_the_newest_end_of_a_change_counts},
            {"who_waits_for_a_yes_is_not_silent", t_who_waits_for_a_yes_is_not_silent},
            {"a_silence_belongs_to_one_project", t_a_silence_belongs_to_one_project})
