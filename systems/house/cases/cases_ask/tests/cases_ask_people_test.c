#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/cases/cases_file/tests/cases_file_kit.h"
#include "systems/house/cases/cases_keep/tests/cases_keep_kit.h"
#include "systems/house/shared/house_access/house_access.h"

enum { ARGS_ROOM = 4096, WANTED_ROOM = 2048, LONG_DESCRIPTION = 3000, FULL_PROFILES = 21, PAIR_CASES = 40 };

static const char fight[] = "{\"title\":\"Fight at the door\",\"place\":\"outside\"}";
static const char spill[] = "{\"title\":\"Spilled drink\",\"place\":\"inside\"}";
static const char guest[] = "{\"alias\":\"guest-a\",\"description\":\"Tall, red jacket.\",\"contacts\":\"guest-a@example.com\"}";
static char args[ARGS_ROOM];
static char wanted[WANTED_ROOM];
static char long_text[LONG_DESCRIPTION + 1];
static cases_keep_state keep;
static cases_file_state file;

static const char *profile_args(uint32_t profile) {
    (void)snprintf(args, sizeof args, "{\"profile\":%u}", (unsigned)profile);
    return args;
}

static const char *case_args(uint32_t case_id) {
    (void)snprintf(args, sizeof args, "{\"case\":%u}", (unsigned)case_id);
    return args;
}

static const char *role_args(uint32_t case_id, uint32_t profile, const char *role) {
    (void)snprintf(args, sizeof args, "{\"case\":%u,\"profile\":%u,\"role\":\"%s\"}", (unsigned)case_id, (unsigned)profile, role);
    return args;
}

static const char *relate_args(uint32_t case_id, uint32_t other, const char *related) {
    (void)snprintf(args, sizeof args, "{\"case\":%u,\"other\":%u,\"related\":%s}", (unsigned)case_id, (unsigned)other, related);
    return args;
}

static bool granted(uint32_t case_id, uint32_t person, const char *level) {
    (void)snprintf(args, sizeof args, "{\"case\":%u,\"person\":%u,\"level\":\"%s\"}", (unsigned)case_id, (unsigned)person, level);
    return ask_bench_did(CASES_TOOL_GRANT, ASK_BENCH_OWNER, args);
}

static uint32_t new_profile(const char *body) {
    bool is_error = true;
    const char *reply = NULL;
    uint32_t profile = 0;
    if (ask_bench_ask_as(CASES_TOOL_SET_PERSON, ASK_BENCH_OWNER, body) != EVTEST_OK || ask_bench_outputs() != 3u) return 0;
    reply = ask_bench_reply(&is_error);
    if (reply == NULL || is_error) return 0;
    profile = ask_bench_number_after(reply, "Saved profile ");
    return ask_bench_fold_outputs() == EVTEST_OK ? profile : 0u;
}

static bool viewed_is(uint8_t action, uint8_t outcome, uint32_t case_id, uint32_t profile) {
    cases_viewed seen;
    if (ask_bench_count_of(CASES_VIEWED) != 1u || !ask_bench_viewed(&seen)) return false;
    return seen.action == action && seen.outcome == outcome && seen.case_id == case_id && seen.profile == profile;
}

static void t_an_owner_makes_and_changes_a_profile_and_each_call_is_audited_once(ctest_t *test) {
    uint32_t profile = 0;
    CHECK(test, ask_bench_reset());
    profile = new_profile(guest);
    CHECK(test, profile != 0u);
    CHECK(test, viewed_is(HOUSE_CASE_SET_PERSON, CASES_SEEN_ALLOWED, 0, profile));
    (void)snprintf(wanted, sizeof wanted, "Profile %u: guest-a\nTall, red jacket.\nContacts: guest-a@example.com\nCases: none\n",
                   (unsigned)profile);
    CHECK(test, ask_bench_answer_is(CASES_TOOL_PERSON, ASK_BENCH_OWNER, profile_args(profile), wanted));
    CHECK(test, viewed_is(HOUSE_CASE_PERSON, CASES_SEEN_ALLOWED, 0, profile));
    (void)snprintf(args, sizeof args, "{\"profile\":%u,\"description\":\"Short.\"}", (unsigned)profile);
    CHECK(test, ask_bench_did(CASES_TOOL_SET_PERSON, ASK_BENCH_OWNER, args));
    CHECK_EQ_U64(test, ask_bench_people()->count, 1);
    (void)snprintf(wanted, sizeof wanted, "Profile %u: guest-a\nShort.\nContacts: guest-a@example.com\nCases: none\n", (unsigned)profile);
    CHECK(test, ask_bench_answer_is(CASES_TOOL_PERSON, ASK_BENCH_OWNER, profile_args(profile), wanted));
}

static void t_only_owners_make_profiles_and_unknown_ids_are_not_found(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_refused_is(CASES_TOOL_SET_PERSON, ASK_BENCH_STAFF, "{\"alias\":\"guest-b\"}",
                                     "Refused: only owners can make or change profiles; nothing was changed.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_SET_PERSON, CASES_SEEN_REFUSED, 0, 0));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_SET_PERSON, ASK_BENCH_OWNER, "{\"profile\":77,\"alias\":\"guest-b\"}",
                                     "Not found: there is no profile 77 that you may see.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_SET_PERSON, CASES_SEEN_NOT_FOUND, 0, 77));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_SET_PERSON, ASK_BENCH_OWNER, "{\"description\":\"No alias.\"}",
                                     "alias is required for a new profile\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_PERSON, ASK_BENCH_OWNER, "{\"profile\":77}",
                                     "Not found: there is no profile 77 that you may see.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_PERSON, CASES_SEEN_NOT_FOUND, 0, 77));
    CHECK_EQ_U64(test, ask_bench_people()->count, 0);
}

static void t_staff_see_a_profile_only_through_a_case_they_may_view(ctest_t *test) {
    uint32_t case_id = 0;
    uint32_t profile = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    profile = new_profile(guest);
    CHECK(test, ask_bench_did(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(case_id, profile, "subject")));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_PERSON, ASK_BENCH_STAFF, profile_args(profile),
                                     ask_bench_fill("Not found: there is no profile # that you may see.\n", profile, 0)));
    CHECK(test, viewed_is(HOUSE_CASE_PERSON, CASES_SEEN_REFUSED, 0, profile));
    CHECK(test, granted(case_id, ASK_BENCH_STAFF, "view"));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_PERSON, ASK_BENCH_STAFF, profile_args(profile),
                                    ask_bench_fill("Profile #: guest-a\nTall, red jacket.\nCases:\n- case #: subject\n", profile, case_id)));
}

static bool viewed_case(uint32_t *profile, uint32_t *lonely) {
    uint32_t case_id = 0;
    if (!ask_bench_reset()) return false;
    case_id = ask_bench_open(fight);
    *profile = new_profile(guest);
    *lonely = new_profile("{\"alias\":\"guest-b\"}");
    return ask_bench_did(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(case_id, *profile, "subject")) &&
           granted(case_id, ASK_BENCH_STAFF, "view");
}

static void t_the_people_list_shows_only_profiles_the_caller_may_see(ctest_t *test) {
    uint32_t profile = 0;
    uint32_t lonely = 0;
    CHECK(test, viewed_case(&profile, &lonely));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_PEOPLE, ASK_BENCH_STAFF, "{}",
                                    ask_bench_fill("- profile #: guest-a (cases: 1)\nShowing 1 of 1 profiles that you may see.\n", profile, 0)));
    CHECK(test, viewed_is(HOUSE_CASE_PEOPLE, CASES_SEEN_ALLOWED, 0, 0));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_PEOPLE, ASK_BENCH_OTHER, "{}", "No profiles that you may see.\n"));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_PEOPLE, ASK_BENCH_OWNER, "{\"offset\":1}",
                                    ask_bench_fill("- profile #: guest-b (cases: 0)\nShowing 1 of 2 profiles that you may see.\n", lonely, 0)));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_PEOPLE, ASK_BENCH_STRANGER, "{}",
                                     "Refused: case files are for owners and the people they grant, signed in as a person; nothing was "
                                     "shown or changed.\n"));
}

static void t_owners_set_and_clear_roles_and_contributors_may_not(ctest_t *test) {
    uint32_t case_id = 0;
    uint32_t profile = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    profile = new_profile(guest);
    CHECK(test, granted(case_id, ASK_BENCH_STAFF, "contribute"));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(case_id, profile, "victim"),
                                    ask_bench_fill("Profile # now has its role in case #.\n", profile, case_id)));
    CHECK_EQ_U64(test, ask_bench_count_of(CASES_PERSON_ROLE), 1);
    CHECK(test, viewed_is(HOUSE_CASE_UPDATE, CASES_SEEN_ALLOWED, case_id, profile));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ROLE, ASK_BENCH_STAFF, role_args(case_id, profile, "subject"),
                                     ask_bench_fill("Refused: you may not do this with case #; nothing was changed.\n", case_id, 0)));
    CHECK(test, viewed_is(HOUSE_CASE_UPDATE, CASES_SEEN_REFUSED, case_id, profile));
}

static void t_owners_clear_a_role_once_and_bad_roles_are_refused(ctest_t *test) {
    uint32_t case_id = 0;
    uint32_t profile = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    profile = new_profile(guest);
    CHECK(test, ask_bench_did(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(case_id, profile, "victim")));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(case_id, profile, "boss"),
                                     "role must be subject, victim, witness, reporter, staff or none\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(case_id, 99, "witness"),
                                     "Not found: there is no profile 99 that you may see.\n"));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(case_id, profile, "none"),
                                    ask_bench_fill("Profile # is no longer part of case #.\n", profile, case_id)));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK_EQ_U64(test, ask_bench_people()->link_count, 0);
    CHECK(test, ask_bench_answer_is(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(case_id, profile, "none"),
                                    ask_bench_fill("Profile # was not part of case #; nothing was changed.\n", profile, case_id)));
    CHECK_EQ_U64(test, ask_bench_outputs(), 2);
}

static void t_owners_link_cases_and_a_viewer_sees_only_links_they_may_view(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, ask_bench_reset());
    first = ask_bench_open(fight);
    second = ask_bench_open(spill);
    CHECK(test, ask_bench_answer_is(CASES_TOOL_RELATE, ASK_BENCH_OWNER, relate_args(first, second, "true"),
                                    ask_bench_fill("Case # is now linked to case #.\n", first, second)));
    CHECK(test, viewed_is(HOUSE_CASE_UPDATE, CASES_SEEN_ALLOWED, first, 0));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK(test, ask_bench_ask_as(CASES_TOOL_GET, ASK_BENCH_OWNER, case_args(first)) == EVTEST_OK);
    CHECK(test, strstr(ask_bench_reply(&(bool){true}), ask_bench_fill("Related cases: #\n", second, 0)) != NULL);
    CHECK(test, granted(first, ASK_BENCH_STAFF, "view"));
    CHECK(test, ask_bench_ask_as(CASES_TOOL_GET, ASK_BENCH_STAFF, case_args(first)) == EVTEST_OK);
    CHECK(test, strstr(ask_bench_reply(&(bool){true}), "Related cases: none\n") != NULL);
}

static void t_a_case_links_to_another_case_once_and_owners_unlink_it(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, ask_bench_reset());
    first = ask_bench_open(fight);
    second = ask_bench_open(spill);
    CHECK(test, ask_bench_did(CASES_TOOL_RELATE, ASK_BENCH_OWNER, relate_args(first, second, "true")));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_RELATE, ASK_BENCH_OWNER, relate_args(first, first, "true"),
                                     "other must be another case\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_RELATE, ASK_BENCH_OWNER, relate_args(first, 12345, "true"),
                                     "Not found: there is no case 12345 that you may see.\n"));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_RELATE, ASK_BENCH_OWNER, relate_args(second, first, "false"),
                                    ask_bench_fill("Case # is no longer linked to case #.\n", second, first)));
    CHECK(test, ask_bench_fold_outputs() == EVTEST_OK);
    CHECK_EQ_U64(test, ask_bench_people()->pair_count, 0);
}

static void preset_cases(uint32_t count) {
    memset(&keep, 0, sizeof keep);
    memset(&file, 0, sizeof file);
    cases_kit_at(ask_bench_time_us);
    for (uint32_t index = 1; index <= count; index++) cases_kit_open(&keep, index, "Case", "");
}

static bool preset_bench(void) {
    return ask_bench_reset() && ask_bench_preset(&keep) && ask_bench_preset_file(&file);
}

static void t_full_profile_tables_refuse_and_keep_every_old_row(ctest_t *test) {
    preset_cases(1);
    for (uint32_t index = 1; index <= CASES_FILE_PROFILES; index++) file_kit_alias(&file, index, "guest");
    CHECK(test, preset_bench());
    CHECK(test, ask_bench_refused_is(CASES_TOOL_SET_PERSON, ASK_BENCH_OWNER, "{\"alias\":\"guest-c\"}",
                                     "Refused: the case files hold 512 profiles, the most they can; nothing was changed.\n"));
    CHECK(test, viewed_is(HOUSE_CASE_SET_PERSON, CASES_SEEN_INVALID, 0, 0));
    CHECK_EQ_U64(test, ask_bench_people()->count, 512);
    CHECK(test, ask_bench_did(CASES_TOOL_SET_PERSON, ASK_BENCH_OWNER, "{\"profile\":1,\"alias\":\"guest-d\"}"));
    CHECK(test, ask_bench_ask_as(CASES_TOOL_PERSON, ASK_BENCH_OWNER, "{\"profile\":512}") == EVTEST_OK);
    CHECK(test, strstr(ask_bench_reply(&(bool){true}), "Profile 512: guest\n") != NULL);
}

static void t_full_profile_texts_refuse_a_long_new_profile(ctest_t *test) {
    file_kit_person person = {.alias = "guest", .description = long_text};
    memset(long_text, 'x', LONG_DESCRIPTION);
    preset_cases(1);
    for (uint32_t index = 1; index <= FULL_PROFILES; index++) {
        person.profile = index;
        file_kit_person_set(&file, &person);
    }
    CHECK(test, preset_bench());
    (void)snprintf(args, sizeof args, "{\"alias\":\"guest\",\"description\":\"%s\"}", long_text);
    CHECK(test, ask_bench_refused_is(CASES_TOOL_SET_PERSON, ASK_BENCH_OWNER, args,
                                     "Refused: the profile texts are full; write shorter texts; nothing was changed.\n"));
    CHECK_EQ_U64(test, ask_bench_people()->count, FULL_PROFILES);
    CHECK(test, new_profile("{\"alias\":\"guest-e\"}") != 0u);
}

static bool full_roles_and_links(void) {
    preset_cases(PAIR_CASES);
    for (uint32_t profile = 1; profile <= CASES_FILE_PROFILE_CASES + 1u; profile++) file_kit_alias(&file, profile, "guest");
    for (uint32_t case_id = 1; case_id <= CASES_FILE_PROFILE_CASES; case_id++) {
        for (uint32_t profile = 1; profile <= CASES_FILE_PROFILE_CASES; profile++) file_kit_role(&file, case_id, profile, 1);
    }
    for (uint32_t index = 0; index < CASES_FILE_PAIRS; index++) file_kit_relate(&file, index / 32u + 1u, index % 32u + 9u, 1);
    return preset_bench();
}

static void t_full_role_and_link_tables_refuse(ctest_t *test) {
    CHECK(test, full_roles_and_links());
    CHECK_EQ_U64(test, ask_bench_people()->link_count, 1024);
    CHECK_EQ_U64(test, ask_bench_people()->pair_count, 256);
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(33, 1, "witness"),
                                     "Refused: the case files hold 1024 profile roles, the most they can; nothing was changed.\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_RELATE, ASK_BENCH_OWNER, relate_args(33, 34, "true"),
                                     "Refused: the case files hold 256 links between cases, the most they can; nothing was changed.\n"));
    CHECK(test, ask_bench_did(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(1, 1, "witness")));
    CHECK(test, ask_bench_did(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(2, 2, "none")));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(33, 1, "witness"),
                                     "Refused: this profile is already part of 32 cases, the most; nothing was changed.\n"));
    CHECK(test, ask_bench_did(CASES_TOOL_ROLE, ASK_BENCH_OWNER, role_args(33, 2, "witness")));
}

CTEST_SUITE("cases_ask_people",
            {"an_owner_makes_and_changes_a_profile_audited_once", t_an_owner_makes_and_changes_a_profile_and_each_call_is_audited_once},
            {"only_owners_make_profiles_and_unknown_ids_are_not_found", t_only_owners_make_profiles_and_unknown_ids_are_not_found},
            {"staff_see_a_profile_only_through_a_case_they_may_view", t_staff_see_a_profile_only_through_a_case_they_may_view},
            {"the_people_list_shows_only_profiles_the_caller_may_see", t_the_people_list_shows_only_profiles_the_caller_may_see},
            {"owners_set_and_clear_roles_and_contributors_may_not", t_owners_set_and_clear_roles_and_contributors_may_not},
            {"owners_clear_a_role_once_and_bad_roles_are_refused", t_owners_clear_a_role_once_and_bad_roles_are_refused},
            {"owners_link_cases_and_a_viewer_sees_only_links_they_view", t_owners_link_cases_and_a_viewer_sees_only_links_they_may_view},
            {"a_case_links_to_another_case_once_and_owners_unlink_it", t_a_case_links_to_another_case_once_and_owners_unlink_it},
            {"full_profile_tables_refuse_and_keep_every_old_row", t_full_profile_tables_refuse_and_keep_every_old_row},
            {"full_profile_texts_refuse_a_long_new_profile", t_full_profile_texts_refuse_a_long_new_profile},
            {"full_role_and_link_tables_refuse", t_full_role_and_link_tables_refuse})
