#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_file/tests/cases_file_kit.h"

static cases_file_state state;
static char big_text[CASES_PROFILE_DESCRIPTION_MAX + 1];
static char alias[16];

static void reset(void) {
    memset(&state, 0, sizeof state);
}

static bool person_is(uint32_t profile, const char *alias_text, const char *description, const char *contacts) {
    cases_file_person_texts texts;
    const cases_file_profile *found = cases_file_profile_of(&state.people, profile);
    if (found == NULL || !cases_file_person_texts_of(&state.people, found, &texts)) return false;
    return file_kit_is(texts.alias, alias_text) && file_kit_is(texts.description, description) && file_kit_is(texts.contacts, contacts);
}

static void t_the_selectors_are_pinned_by_size(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(cases_people), 88088);
    CHECK_EQ_U64(test, sizeof(cases_entries), 163856);
    CHECK_EQ_U64(test, sizeof(cases_actions), 77840);
    CHECK_EQ_U64(test, cases_file_module.state_bytes, 329784);
    CHECK_EQ_U64(test, cases_file_module.selector_count, 3);
    CHECK_EQ_STR(test, cases_file_module.selectors[0].name, "cases.people");
    CHECK_EQ_STR(test, cases_file_module.selectors[1].name, "cases.entries");
    CHECK_EQ_STR(test, cases_file_module.selectors[2].name, "cases.actions");
    CHECK_EQ_U64(test, cases_file_module.selectors[0].fold_count, 4);
    CHECK_EQ_U64(test, cases_file_module.selectors[1].fold_count, 1);
    CHECK_EQ_U64(test, cases_file_module.selectors[2].fold_count, 3);
}

static void t_a_person_set_keeps_the_alias_and_a_second_one_replaces_it(ctest_t *test) {
    file_kit_person first = {.profile = 41, .alias = "guest-a", .description = "Tall, red cap.", .contacts = "guest-a@example.com"};
    file_kit_person second = {.profile = 41, .alias = "guest-b", .description = "Short."};
    reset();
    file_kit_person_set(&state, &first);
    file_kit_alias(&state, 42, "guest-c");
    CHECK(test, person_is(41, "guest-a", "Tall, red cap.", "guest-a@example.com"));
    CHECK_EQ_U64(test, state.people.used, 47);
    file_kit_person_set(&state, &second);
    CHECK(test, person_is(41, "guest-b", "Short.", ""));
    CHECK(test, person_is(42, "guest-c", "", ""));
    CHECK_EQ_U64(test, state.people.used, 20);
    CHECK_EQ_U64(test, state.people.count, 2);
    CHECK_EQ_U64(test, state.people.dropped, 0);
    CHECK(test, file_kit_sound(&state));
}

static void t_wrong_person_records_change_nothing(ctest_t *test) {
    cases_person_set event = {.profile = 41, .editor = 9, .alias_bytes = 3};
    reset();
    file_kit_alias(&state, 41, "");
    file_kit_alias(&state, 0, "guest-a");
    file_kit_fold(&state, CASES_PERSON_SET, &event, sizeof event);
    event.alias_bytes = CASES_ALIAS_MAX + 1;
    file_kit_fold(&state, CASES_PERSON_SET, &event, sizeof event);
    CHECK_EQ_U64(test, state.people.count, 0);
    CHECK_EQ_U64(test, state.people.dropped, 4);
    CHECK(test, file_kit_sound(&state));
}

static void t_an_erased_profile_loses_its_text_and_takes_no_change(ctest_t *test) {
    reset();
    file_kit_alias(&state, 41, "guest-a");
    file_kit_alias(&state, 42, "guest-b");
    file_kit_erase_profile(&state, 41);
    file_kit_alias(&state, 41, "guest-z");
    CHECK(test, !person_is(41, "guest-a", "", ""));
    CHECK(test, person_is(42, "guest-b", "", ""));
    CHECK_EQ_U64(test, state.people.profiles[0].erased, 1);
    CHECK_EQ_U64(test, state.people.used, 7);
    CHECK_EQ_U64(test, state.people.dropped, 1);
    CHECK(test, file_kit_sound(&state));
}

static void t_the_people_hold_512_profiles_and_refuse_the_next(ctest_t *test) {
    reset();
    for (uint32_t profile = 1; profile <= CASES_FILE_PROFILES; profile++) {
        (void)snprintf(alias, sizeof alias, "guest-%u", profile);
        file_kit_alias(&state, profile, alias);
    }
    CHECK_EQ_U64(test, state.people.count, 512);
    file_kit_alias(&state, 9999, "guest-new");
    CHECK_EQ_U64(test, state.people.count, 512);
    CHECK_EQ_U64(test, state.people.dropped, 1);
    CHECK(test, cases_file_profile_of(&state.people, 9999) == NULL);
    CHECK(test, person_is(1, "guest-1", "", ""));
    CHECK_EQ_U64(test, cases_file_people_room(&state.people, 9999), 0);
    file_kit_alias(&state, 1, "guest-one");
    CHECK(test, person_is(1, "guest-one", "", ""));
    CHECK(test, file_kit_sound(&state));
}

static void t_a_full_pool_refuses_a_text_and_keeps_the_old_one(ctest_t *test) {
    file_kit_person person = {.alias = "guest", .description = big_text};
    reset();
    memset(big_text, 'd', CASES_PROFILE_DESCRIPTION_MAX);
    for (uint32_t profile = 1; profile <= 21; profile++) {
        person.profile = profile;
        file_kit_person_set(&state, &person);
    }
    CHECK_EQ_U64(test, state.people.used, 63105);
    CHECK_EQ_U64(test, cases_file_people_room(&state.people, 99), 2431);
    person.profile = 99;
    file_kit_person_set(&state, &person);
    CHECK(test, cases_file_profile_of(&state.people, 99) == NULL);
    person = (file_kit_person){.profile = 22, .alias = "guest", .description = big_text + 600};
    file_kit_person_set(&state, &person);
    CHECK_EQ_U64(test, state.people.used, 65510);
    person = (file_kit_person){.profile = 1, .alias = "guest", .description = big_text, .contacts = big_text + 2000};
    file_kit_person_set(&state, &person);
    CHECK_EQ_U64(test, state.people.dropped, 2);
    CHECK_EQ_U64(test, state.people.profiles[0].description_bytes, 3000);
    CHECK_EQ_U64(test, state.people.profiles[0].contacts_bytes, 0);
    file_kit_alias(&state, 1, "guest-a");
    CHECK(test, person_is(1, "guest-a", "", ""));
    CHECK_EQ_U64(test, state.people.used, 62512);
    CHECK(test, file_kit_sound(&state));
}

static void t_roles_link_change_and_unlink(ctest_t *test) {
    reset();
    file_kit_role(&state, 7, 41, CASES_ROLE_SUBJECT);
    file_kit_role(&state, 8, 41, CASES_ROLE_WITNESS);
    file_kit_role(&state, 7, 42, CASES_ROLE_VICTIM);
    file_kit_role(&state, 7, 41, CASES_ROLE_REPORTER);
    CHECK_EQ_U64(test, state.people.link_count, 3);
    CHECK_EQ_U64(test, cases_file_link_of(&state.people, 7, 41)->role, CASES_ROLE_REPORTER);
    CHECK_EQ_U64(test, cases_file_profile_links(&state.people, 41), 2);
    file_kit_role(&state, 7, 41, CASES_ROLE_NONE);
    CHECK(test, cases_file_link_of(&state.people, 7, 41) == NULL);
    CHECK_EQ_U64(test, state.people.links[0].case_id, 8);
    CHECK_EQ_U64(test, state.people.links[1].profile, 42);
    file_kit_role(&state, 7, 41, CASES_ROLE_STAFF + 1);
    file_kit_role(&state, 0, 41, CASES_ROLE_SUBJECT);
    CHECK_EQ_U64(test, state.people.dropped, 2);
    CHECK(test, file_kit_sound(&state));
}

static void t_links_stop_at_32_cases_a_profile_and_1024_in_all(ctest_t *test) {
    reset();
    for (uint32_t case_id = 1; case_id <= CASES_FILE_PROFILE_CASES + 1u; case_id++) file_kit_role(&state, case_id, 41, 1);
    CHECK_EQ_U64(test, cases_file_profile_links(&state.people, 41), 32);
    CHECK_EQ_U64(test, state.people.dropped, 1);
    for (uint32_t profile = 100; state.people.link_count < CASES_FILE_LINKS; profile++) file_kit_role(&state, 5, profile, 2);
    file_kit_role(&state, 6, 42, CASES_ROLE_WITNESS);
    CHECK_EQ_U64(test, state.people.link_count, 1024);
    CHECK_EQ_U64(test, state.people.dropped, 2);
    CHECK(test, cases_file_link_of(&state.people, 6, 42) == NULL);
    file_kit_role(&state, 1, 41, CASES_ROLE_VICTIM);
    CHECK_EQ_U64(test, cases_file_link_of(&state.people, 1, 41)->role, CASES_ROLE_VICTIM);
    CHECK(test, file_kit_sound(&state));
}

static void t_related_cases_are_one_pair_either_way(ctest_t *test) {
    reset();
    file_kit_relate(&state, 9, 4, 1);
    file_kit_relate(&state, 4, 9, 1);
    CHECK_EQ_U64(test, state.people.pair_count, 1);
    CHECK(test, cases_file_related(&state.people, 9, 4) && cases_file_related(&state.people, 4, 9));
    file_kit_relate(&state, 4, 4, 1);
    file_kit_relate(&state, 9, 4, 0);
    CHECK(test, !cases_file_related(&state.people, 4, 9));
    for (uint32_t other = 10; other < 10u + CASES_FILE_PAIRS + 1u; other++) file_kit_relate(&state, 1, other, 1);
    CHECK_EQ_U64(test, state.people.pair_count, 256);
    CHECK_EQ_U64(test, state.people.dropped, 2);
    CHECK(test, !cases_file_related(&state.people, 1, 10u + CASES_FILE_PAIRS));
    CHECK(test, file_kit_sound(&state));
}

static void t_new_profile_ids_are_random_and_unused(ctest_t *test) {
    uint32_t first = 0;
    reset();
    first = cases_file_new_profile(&state.people, 5);
    CHECK(test, first != 0u);
    CHECK_EQ_U64(test, cases_file_new_profile(&state.people, 5), first);
    file_kit_alias(&state, first, "guest-a");
    CHECK(test, cases_file_new_profile(&state.people, 5) != first);
    CHECK(test, cases_file_new_profile(&state.people, 6) != first);
}

CTEST_SUITE("cases_file_people", {"the_selectors_are_pinned_by_size", t_the_selectors_are_pinned_by_size},
            {"a_person_set_keeps_the_alias_and_a_second_one_replaces_it", t_a_person_set_keeps_the_alias_and_a_second_one_replaces_it},
            {"wrong_person_records_change_nothing", t_wrong_person_records_change_nothing},
            {"an_erased_profile_loses_its_text_and_takes_no_change", t_an_erased_profile_loses_its_text_and_takes_no_change},
            {"the_people_hold_512_profiles_and_refuse_the_next", t_the_people_hold_512_profiles_and_refuse_the_next},
            {"a_full_pool_refuses_a_text_and_keeps_the_old_one", t_a_full_pool_refuses_a_text_and_keeps_the_old_one},
            {"roles_link_change_and_unlink", t_roles_link_change_and_unlink},
            {"links_stop_at_32_cases_a_profile_and_1024_in_all", t_links_stop_at_32_cases_a_profile_and_1024_in_all},
            {"related_cases_are_one_pair_either_way", t_related_cases_are_one_pair_either_way},
            {"new_profile_ids_are_random_and_unused", t_new_profile_ids_are_random_and_unused})
