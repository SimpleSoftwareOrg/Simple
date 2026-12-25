#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "apps/club/face/tests/invented/build_file.h"
#include "apps/club/face/tests/invented/invented.h"
#include "ctest/ctest.h"
#include "tools/e2e/keys/emails.h"
#include "tools/e2e/keys/tokens.h"

enum { LISTED_MAX = 16 };

static const char *const ALLOWED[] = {"calendar", "shifts", "menu",   "recipes", "knowhow", "supply",
                                      "money",    "office", "guests", "cases",   "posting"};

static bool allowed_name(core_str_t name) {
    for (size_t index = 0; index < sizeof ALLOWED / sizeof ALLOWED[0]; index++) {
        if (core_str_eq(name, core_str_from_cstr(ALLOWED[index]))) {
            return true;
        }
    }
    return false;
}

static bool family_of(core_str_t file, core_str_t *name) {
    core_str_t skipped;
    core_str_t rest;
    return core_str_split_once(file, core_str_from_cstr("invented_"), &skipped, &rest) &&
           core_str_split_once(rest, core_str_from_cstr(".c"), name, &skipped);
}

static uint32_t listed_names(core_str_t build, core_str_t *names) {
    core_str_t skipped;
    core_str_t list;
    core_str_t file;
    uint32_t count = 0;
    if (!core_str_split_once(build, core_str_from_cstr("\nFAMILY_SOURCES = ["), &skipped, &list) ||
        !core_str_split_once(list, core_str_from_cstr("]"), &list, &skipped)) {
        return LISTED_MAX;
    }
    while (count < LISTED_MAX && core_str_split_once(list, core_str_from_cstr("\""), &skipped, &list) &&
           core_str_split_once(list, core_str_from_cstr("\""), &file, &list)) {
        if (!family_of(file, &names[count])) {
            return LISTED_MAX;
        }
        count++;
    }
    return count;
}

static uint32_t times_listed(const core_str_t *names, uint32_t count, core_str_t name) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        found += core_str_eq(names[index], name) ? 1U : 0U;
    }
    return found;
}

static bool families_fit(core_str_t file, const invented_family *const *families) {
    core_str_t names[LISTED_MAX];
    uint32_t count = listed_names(file, names);
    uint32_t held = 0;
    while (held < LISTED_MAX && families[held] != NULL) {
        core_str_t name = core_str_from_cstr(families[held]->name);
        if (!allowed_name(name) || times_listed(names, count, name) != 1U) {
            return false;
        }
        held++;
    }
    return held == count;
}

static const invented_family CALENDAR = {.name = "calendar"};
static const invented_family OTHER = {.name = "calendars"};

static void t_every_family_of_the_folder_is_listed_under_its_name(ctest_t *test) {
    core_str_t file = {(const char *)invented_build_file, invented_build_file_len};
    CHECK(test, families_fit(file, invented_families));
}

static void t_a_file_without_its_family_is_refused(ctest_t *test) {
    const invented_family *const none[] = {NULL};
    CHECK(test, !families_fit(core_str_from_cstr("\nFAMILY_SOURCES = [\"invented_calendar.c\"]"), none));
}

static void t_a_family_with_another_name_is_refused(ctest_t *test) {
    const invented_family *const other[] = {&OTHER, NULL};
    CHECK(test, !families_fit(core_str_from_cstr("\nFAMILY_SOURCES = [\"invented_calendars.c\"]"), other));
}

static void t_a_family_without_a_file_or_twice_is_refused(ctest_t *test) {
    const invented_family *const one[] = {&CALENDAR, NULL};
    const invented_family *const two[] = {&CALENDAR, &CALENDAR, NULL};
    CHECK(test, families_fit(core_str_from_cstr("\nFAMILY_SOURCES = [\"invented_calendar.c\"]"), one));
    CHECK(test, !families_fit(core_str_from_cstr("\nFAMILY_SOURCES = []"), one));
    CHECK(test, !families_fit(core_str_from_cstr("\nFAMILY_SOURCES = [\"invented_calendar.c\"]"), two));
}

static bool has_line(core_str_t file, const char *start, const char *after) {
    char line[128];
    core_buf_t room;
    if (!core_buf_init(&room, line, sizeof line)) {
        return false;
    }
    core_buf_put_str(&room, core_str_from_cstr("\n"));
    core_buf_put_str(&room, core_str_from_cstr(start));
    core_buf_put_str(&room, core_str_from_cstr(after));
    core_str_t wanted = core_buf_str(&room);
    core_str_t first = {wanted.ptr + 1, wanted.len - 1};
    return core_str_starts_with(file, first) || core_str_find(file, wanted) != CORE_NPOS;
}

static void t_every_token_and_address_stands_in_the_key_fixture(ctest_t *test) {
    core_str_t tokens = {(const char *)e2e_tokens, e2e_tokens_len};
    core_str_t emails = {(const char *)e2e_emails, e2e_emails_len};
    for (uint32_t index = 0; index < INVENTED_ASKERS; index++) {
        const invented_person *person = &invented_people[index];
        CHECK(test, person->door_token == NULL || has_line(tokens, person->door_token, " "));
        CHECK(test, person->page_token == NULL || has_line(tokens, person->page_token, " "));
        CHECK(test, person->email == NULL || has_line(emails, person->door_token, " "));
        CHECK(test, person->email == NULL || core_str_find(emails, core_str_from_cstr(person->email)) != CORE_NPOS);
    }
}

static void t_the_six_people_and_six_more_are_these(ctest_t *test) {
    static const char *const kinds[INVENTED_ASKERS] = {"owner",   "bar",    "head bar",  "door",
                                                       "events",  "office", "never listed", "removed",
                                                       "ended",   "reader", "rehearsal", "no token"};
    static const uint32_t counts[INVENTED_ASKERS] = {0, 0, 2, 1, 3, 4, 0, 0, 1, 0, 0, 0};
    for (uint32_t index = 0; index < INVENTED_ASKERS; index++) {
        CHECK(test, strcmp(invented_people[index].kind, kinds[index]) == 0);
        CHECK_EQ_I64(test, invented_people[index].right_count, counts[index]);
    }
}

static uint8_t level_of(const invented_person *person, uint16_t area) {
    for (uint32_t index = 0; index < person->right_count; index++) {
        const invented_right *right = &person->rights[index];
        if (right->area == area && (right->until_utc == 0 || right->until_utc > INVENTED_NOW_S)) {
            return right->level;
        }
    }
    return 0;
}

static void t_every_right_names_an_area_of_the_people_catalog(ctest_t *test) {
    for (uint32_t index = 0; index < INVENTED_ASKERS; index++) {
        for (uint32_t right = 0; right < invented_people[index].right_count; right++) {
            CHECK(test, may_area_of(&people_areas, invented_people[index].rights[right].area) != NULL);
        }
    }
}

static void t_an_ended_right_holds_nothing(ctest_t *test) {
    CHECK_EQ_I64(test, level_of(&invented_people[8], PEOPLE_AREA_NIGHT), 0);
    CHECK_EQ_I64(test, level_of(&invented_people[4], PEOPLE_AREA_NIGHT), MAY_CHANGE);
}

static bool one_has_action_without_argument(uint16_t action, uint16_t argument) {
    for (uint32_t index = 0; index < INVENTED_PEOPLE; index++) {
        const invented_person *person = &invented_people[index];
        if (level_of(person, action) == MAY_CHANGE && level_of(person, argument) < MAY_CHANGE) {
            return true;
        }
    }
    return false;
}

static void t_every_argument_row_has_a_person_with_the_action_only(ctest_t *test) {
    CHECK(test, one_has_action_without_argument(PEOPLE_AREA_ROSTER, PEOPLE_AREA_PAY));
    CHECK(test, one_has_action_without_argument(PEOPLE_AREA_GUESTS, PEOPLE_AREA_CONTACTS));
}

CTEST_SUITE("invented_names",
            {"every_family_of_the_folder_is_listed_under_its_name", t_every_family_of_the_folder_is_listed_under_its_name},
            {"a_file_without_its_family_is_refused", t_a_file_without_its_family_is_refused},
            {"a_family_with_another_name_is_refused", t_a_family_with_another_name_is_refused},
            {"a_family_without_a_file_or_twice_is_refused", t_a_family_without_a_file_or_twice_is_refused},
            {"every_token_and_address_stands_in_the_key_fixture", t_every_token_and_address_stands_in_the_key_fixture},
            {"the_six_people_and_six_more_are_these", t_the_six_people_and_six_more_are_these},
            {"every_right_names_an_area_of_the_people_catalog", t_every_right_names_an_area_of_the_people_catalog},
            {"an_ended_right_holds_nothing", t_an_ended_right_holds_nothing},
            {"every_argument_row_has_a_person_with_the_action_only", t_every_argument_row_has_a_person_with_the_action_only})
