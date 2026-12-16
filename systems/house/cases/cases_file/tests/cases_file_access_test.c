#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_file/cases_file_access.h"
#include "systems/house/cases/cases_file/tests/cases_file_kit.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"

enum { TODAY = 20800, OWNER = 1, GRANTED = 2, OTHER = 3, REMOVED = 4 };

enum { CASE_OPEN = 500, CASE_UNGRANTED = 501, CASE_CLOSED = 502, CASE_ERASED = 503, CASE_ENDED = 504, CASE_LAST_DAY = 505, CASE_MISSING = 599 };

enum {
    IN_OPEN = 10,
    IN_UNGRANTED = 11,
    IN_CLOSED = 12,
    IN_ERASED = 13,
    IN_ENDED = 14,
    IN_LAST_DAY = 15,
    IN_NONE = 16,
    IN_TWO = 17,
    GONE = 18,
    MISSING = 99
};

typedef struct access_row {
    uint32_t number;
    uint8_t owner;
    uint8_t granted;
    uint32_t owner_cases;
    uint32_t granted_cases;
} access_row;

static cases_keep_state keep;
static cases_file_state file;
static cases_file_rights room;

static const access_row profile_rows[] = {
    {IN_OPEN, HOUSE_ALLOWED, HOUSE_ALLOWED, 1, 1},       {IN_UNGRANTED, HOUSE_ALLOWED, HOUSE_NOT_FOUND, 1, 0},
    {IN_CLOSED, HOUSE_ALLOWED, HOUSE_ALLOWED, 1, 1},     {IN_ERASED, HOUSE_ALLOWED, HOUSE_NOT_FOUND, 0, 0},
    {IN_ENDED, HOUSE_ALLOWED, HOUSE_NOT_FOUND, 1, 0},    {IN_LAST_DAY, HOUSE_ALLOWED, HOUSE_ALLOWED, 1, 1},
    {IN_NONE, HOUSE_ALLOWED, HOUSE_NOT_FOUND, 0, 0},     {IN_TWO, HOUSE_ALLOWED, HOUSE_ALLOWED, 2, 1},
    {GONE, HOUSE_NOT_FOUND, HOUSE_NOT_FOUND, 1, 1},      {MISSING, HOUSE_NOT_FOUND, HOUSE_NOT_FOUND, 0, 0},
};

static const access_row case_rows[] = {
    {.number = CASE_OPEN, .owner = 1, .granted = 1},   {.number = CASE_UNGRANTED, .owner = 1}, {.number = CASE_CLOSED, .owner = 1, .granted = 1},
    {.number = CASE_ERASED},                           {.number = CASE_ENDED, .owner = 1},     {.number = CASE_LAST_DAY, .owner = 1, .granted = 1},
    {.number = CASE_MISSING},
};

static const house_caller callers[] = {
    {0},
    {.person = OWNER, .caller_class = HOUSE_CALLER_PERSON, .role = HOUSE_ROLE_OWNER, .active = true, .door = true},
    {.person = GRANTED, .caller_class = HOUSE_CALLER_PERSON, .role = HOUSE_ROLE_STAFF, .active = true, .door = true},
    {.person = OTHER, .caller_class = HOUSE_CALLER_PERSON, .role = HOUSE_ROLE_STAFF, .active = true, .door = true},
    {.person = REMOVED, .caller_class = HOUSE_CALLER_PERSON, .role = HOUSE_ROLE_NONE},
};

static cases_file_viewer viewer_of(uint32_t person) {
    return (cases_file_viewer){.caller = &callers[person], .book = &keep.book, .people = &file.people, .room = &room, .today = TODAY};
}

static void make_cases(void) {
    static const uint32_t open[] = {CASE_OPEN, CASE_UNGRANTED, CASE_ERASED, CASE_ENDED, CASE_LAST_DAY};
    cases_kit_case closed = {.case_id = CASE_CLOSED, .number = 2026900, .editor = KIT_EDITOR, .status = CASES_STATUS_CLOSED,
                             .place = CASES_PLACE_INSIDE, .reason = CASES_REASON_LEGAL_EVIDENCE, .title = "Closed", .description = ""};
    memset(&keep, 0, sizeof keep);
    for (uint32_t index = 0; index < sizeof open / sizeof open[0]; index++) cases_kit_open(&keep, open[index], "Title", "");
    cases_kit_set(&keep, &closed);
    cases_kit_grant(&keep, CASE_OPEN, GRANTED, CASES_LEVEL_VIEW);
    cases_kit_grant(&keep, CASE_CLOSED, GRANTED, CASES_LEVEL_VIEW);
    cases_kit_grant(&keep, CASE_ERASED, GRANTED, CASES_LEVEL_VIEW);
    cases_kit_grant_until(&keep, CASE_ENDED, GRANTED, TODAY - 1);
    cases_kit_grant_until(&keep, CASE_LAST_DAY, GRANTED, TODAY);
    cases_kit_erase(&keep, CASE_ERASED);
}

static void make_profiles(void) {
    static const uint32_t links[][2] = {{CASE_OPEN, IN_OPEN}, {CASE_UNGRANTED, IN_UNGRANTED}, {CASE_CLOSED, IN_CLOSED}, {CASE_ERASED, IN_ERASED},
                                        {CASE_ENDED, IN_ENDED}, {CASE_LAST_DAY, IN_LAST_DAY}, {CASE_UNGRANTED, IN_TWO}, {CASE_OPEN, IN_TWO},
                                        {CASE_OPEN, GONE}};
    memset(&file, 0, sizeof file);
    for (uint32_t profile = IN_OPEN; profile <= GONE; profile++) file_kit_alias(&file, profile, "guest-a");
    for (uint32_t index = 0; index < sizeof links / sizeof links[0]; index++) {
        file_kit_role(&file, links[index][0], links[index][1], CASES_ROLE_SUBJECT);
    }
    file_kit_erase_profile(&file, GONE);
}

static void make_all(void) {
    make_cases();
    make_profiles();
}

static uint8_t answer_for(uint32_t person, uint32_t profile) {
    cases_file_viewer viewer = viewer_of(person);
    return cases_file_profile_verdict(&viewer, cases_file_profile_of(&file.people, profile), HOUSE_CASE_PERSON).answer;
}

static void t_who_may_see_which_profile(ctest_t *test) {
    make_all();
    for (uint32_t index = 0; index < sizeof profile_rows / sizeof profile_rows[0]; index++) {
        const access_row *row = &profile_rows[index];
        CHECK_EQ_U64(test, answer_for(OWNER, row->number), row->owner);
        CHECK_EQ_U64(test, answer_for(GRANTED, row->number), row->granted);
        CHECK_EQ_U64(test, answer_for(OTHER, row->number), HOUSE_NOT_FOUND);
        CHECK_EQ_U64(test, answer_for(REMOVED, row->number), HOUSE_REFUSED);
    }
}

static void t_the_short_question_gives_the_same_answer(ctest_t *test) {
    make_all();
    for (uint32_t person = OWNER; person <= REMOVED; person++) {
        cases_file_viewer viewer = viewer_of(person);
        for (uint32_t profile = IN_OPEN; profile <= GONE; profile++) {
            bool seen = cases_file_may_see_profile(&viewer, cases_file_profile_of(&file.people, profile));
            CHECK_EQ_U64(test, seen, answer_for(person, profile) == HOUSE_ALLOWED);
        }
    }
}

static void t_who_may_see_which_case(ctest_t *test) {
    cases_file_viewer owner = viewer_of(OWNER);
    cases_file_viewer granted = viewer_of(GRANTED);
    cases_file_viewer other = viewer_of(OTHER);
    cases_file_viewer removed = viewer_of(REMOVED);
    make_all();
    for (uint32_t index = 0; index < sizeof case_rows / sizeof case_rows[0]; index++) {
        const access_row *row = &case_rows[index];
        CHECK_EQ_U64(test, cases_file_may_see_case(&owner, row->number), row->owner);
        CHECK_EQ_U64(test, cases_file_may_see_case(&granted, row->number), row->granted);
        CHECK(test, !cases_file_may_see_case(&other, row->number));
        CHECK(test, !cases_file_may_see_case(&removed, row->number));
    }
}

static void t_a_profile_counts_only_the_cases_the_viewer_may_see(ctest_t *test) {
    cases_file_viewer owner = viewer_of(OWNER);
    cases_file_viewer granted = viewer_of(GRANTED);
    cases_file_viewer other = viewer_of(OTHER);
    make_all();
    for (uint32_t index = 0; index < sizeof profile_rows / sizeof profile_rows[0]; index++) {
        const access_row *row = &profile_rows[index];
        CHECK_EQ_U64(test, cases_file_profile_cases(&owner, row->number), row->owner_cases);
        CHECK_EQ_U64(test, cases_file_profile_cases(&granted, row->number), row->granted_cases);
        CHECK_EQ_U64(test, cases_file_profile_cases(&other, row->number), 0);
    }
}

static void t_only_an_owner_may_make_a_profile(ctest_t *test) {
    static const uint8_t wanted[] = {0, HOUSE_ALLOWED, HOUSE_NOT_FOUND, HOUSE_NOT_FOUND, HOUSE_REFUSED};
    make_all();
    for (uint32_t person = OWNER; person <= REMOVED; person++) {
        cases_file_viewer viewer = viewer_of(person);
        CHECK_EQ_U64(test, cases_file_profile_verdict(&viewer, NULL, HOUSE_CASE_SET_PERSON).answer, wanted[person]);
    }
}

CTEST_SUITE("cases_file_access", {"who_may_see_which_profile", t_who_may_see_which_profile},
            {"the_short_question_gives_the_same_answer", t_the_short_question_gives_the_same_answer},
            {"who_may_see_which_case", t_who_may_see_which_case},
            {"a_profile_counts_only_the_cases_the_viewer_may_see", t_a_profile_counts_only_the_cases_the_viewer_may_see},
            {"only_an_owner_may_make_a_profile", t_only_an_owner_may_make_a_profile})
