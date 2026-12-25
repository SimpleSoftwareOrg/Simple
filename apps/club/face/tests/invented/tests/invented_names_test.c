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

typedef struct expected_right {
    uint16_t area;
    uint8_t level;
    int64_t until_utc;
} expected_right;

typedef struct expected_person {
    const char *kind, *name, *email, *door_token, *page_token;
    uint32_t right_count;
    expected_right rights[4];
} expected_person;

static const expected_person EXPECTED[INVENTED_ASKERS] = {
    {"owner", "Owner Example", "caller01@example.org", "caller01", "page01", 0, {{0, 0, 0}}},
    {"bar", "Bar Example", "caller02@example.org", "caller02", "page02", 0, {{0, 0, 0}}},
    {"head bar", "Head Bar Example", "caller03@example.org", "caller03", "page03", 2, {{7, 2, 0}, {8, 2, 0}}},
    {"door", "Door Example", "caller04@example.org", "caller04", "page04", 1, {{1, 1, 0}}},
    {"events", "Events Example", "caller05@example.org", "caller05", "page05", 3, {{5, 2, 0}, {3, 2, 0}, {7, 1, 0}}},
    {"office", "Office Example", "caller06@example.org", "caller06", "page06", 4,
     {{6, 2, 0}, {4, 1, 0}, {2, 1, 0}, {1, 2, 0}}},
    {"never listed", "Unlisted Example", "caller07@example.org", "caller07", "page07", 0, {{0, 0, 0}}},
    {"removed", "Bar Example", "caller08@example.org", "caller08", "page08", 0, {{0, 0, 0}}},
    {"ended", "Ended Example", "caller09@example.org", "caller09", "page09", 1, {{5, 2, 1800007200}}},
    {"reader", "Reader Example", NULL, "service_reader", NULL, 0, {{0, 0, 0}}},
    {"rehearsal", "Rehearsal Example", NULL, NULL, NULL, 0, {{0, 0, 0}}},
    {"no token", "Nobody Example", NULL, NULL, NULL, 0, {{0, 0, 0}}}};

static bool same_text(const char *left, const char *right) {
    if (left == NULL || right == NULL) {
        return left == right;
    }
    return strcmp(left, right) == 0;
}

static bool has_line(core_str_t file, const char *start, const char *after) {
    core_str_t rest = file;
    core_str_t line;
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
        core_str_t first;
        core_str_t second;
        if (core_str_split_once(line, core_str_from_cstr(" "), &first, &second) &&
            core_str_eq(first, core_str_from_cstr(start)) &&
            (after == NULL || core_str_eq(second, core_str_from_cstr(after)))) {
            return true;
        }
    }
    return false;
}

static void t_every_token_and_address_stands_in_the_key_fixture(ctest_t *test) {
    core_str_t tokens = {(const char *)e2e_tokens, e2e_tokens_len};
    core_str_t emails = {(const char *)e2e_emails, e2e_emails_len};
    for (uint32_t index = 0; index < INVENTED_ASKERS; index++) {
        const invented_person *person = &invented_people[index];
        CHECK(test, person->door_token == NULL || has_line(tokens, person->door_token, NULL));
        CHECK(test, person->page_token == NULL || has_line(tokens, person->page_token, NULL));
        CHECK(test, person->email == NULL || has_line(emails, person->door_token, person->email));
    }
}

static uint32_t times_held(const char *text) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < INVENTED_ASKERS; index++) {
        const invented_person *person = &invented_people[index];
        found += same_text(person->email, text) ? 1U : 0U;
        found += same_text(person->door_token, text) ? 1U : 0U;
        found += same_text(person->page_token, text) ? 1U : 0U;
    }
    return found;
}

static void t_no_two_askers_share_a_token_or_an_address(ctest_t *test) {
    for (uint32_t index = 0; index < INVENTED_ASKERS; index++) {
        const invented_person *person = &invented_people[index];
        CHECK(test, person->email == NULL || times_held(person->email) == 1U);
        CHECK(test, person->door_token == NULL || times_held(person->door_token) == 1U);
        CHECK(test, person->page_token == NULL || times_held(person->page_token) == 1U);
    }
}

static void t_the_twelve_askers_are_these(ctest_t *test) {
    for (uint32_t index = 0; index < INVENTED_ASKERS; index++) {
        const invented_person *person = &invented_people[index];
        const expected_person *wanted = &EXPECTED[index];
        CHECK(test, same_text(person->kind, wanted->kind) && same_text(person->name, wanted->name));
        CHECK(test, same_text(person->email, wanted->email));
        CHECK(test, same_text(person->door_token, wanted->door_token));
        CHECK(test, same_text(person->page_token, wanted->page_token));
        CHECK_EQ_I64(test, person->right_count, wanted->right_count);
    }
}

static void check_rights(ctest_t *test, const invented_person *person, const expected_person *wanted) {
    for (uint32_t index = 0; index < wanted->right_count && index < person->right_count; index++) {
        CHECK_EQ_I64(test, person->rights[index].area, wanted->rights[index].area);
        CHECK_EQ_I64(test, person->rights[index].level, wanted->rights[index].level);
        CHECK_EQ_I64(test, person->rights[index].until_utc, wanted->rights[index].until_utc);
    }
}

static void t_every_right_has_this_area_level_and_end(ctest_t *test) {
    for (uint32_t index = 0; index < INVENTED_ASKERS; index++) {
        check_rights(test, &invented_people[index], &EXPECTED[index]);
    }
}

static void t_only_the_removed_person_shares_a_name_with_the_bar_person(ctest_t *test) {
    for (uint32_t left = 0; left < INVENTED_ASKERS; left++) {
        for (uint32_t right = left + 1; right < INVENTED_ASKERS; right++) {
            bool same = same_text(invented_people[left].name, invented_people[right].name);
            CHECK_EQ_I64(test, same, left == 1 && right == 7);
        }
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
            {"no_two_askers_share_a_token_or_an_address", t_no_two_askers_share_a_token_or_an_address},
            {"the_twelve_askers_are_these", t_the_twelve_askers_are_these},
            {"every_right_has_this_area_level_and_end", t_every_right_has_this_area_level_and_end},
            {"only_the_removed_person_shares_a_name_with_the_bar_person",
             t_only_the_removed_person_shares_a_name_with_the_bar_person},
            {"every_right_names_an_area_of_the_people_catalog", t_every_right_names_an_area_of_the_people_catalog},
            {"an_ended_right_holds_nothing", t_an_ended_right_holds_nothing},
            {"every_argument_row_has_a_person_with_the_action_only", t_every_argument_row_has_a_person_with_the_action_only})
