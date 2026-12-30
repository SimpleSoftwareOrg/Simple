#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/access/work/access_view/tests/access_view_bench.h"

static char g_expected[ROWS_TEXT_MAX];

static void t_an_owner_sees_all_people_in_order(ctest_t *test) {
    static const char expected[] =
        "6 people.\n"
        "Person 1: owner, in every team.\n"
        "Person 2: member, in 1 team.\n"
        "  project 70 since 2026-12-23 10:00 UTC, taken in by person 1\n"
        "Person 3: member, in no team.\n"
        "Person 4: member, in no team.\n"
        "Person 5: member, in 2 teams.\n"
        "  project 70 since 2026-12-23 10:00 UTC, taken in by person 3\n"
        "  project 80 since 2026-12-23 10:00 UTC, by act 902\n"
        "Person 70: member, in no team.\n";
    access_view_bench_load_fixture();
    access_view_bench_ask_list(ACCESS_TOOL_PEOPLE_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(expected, false, 77));
}

static void t_a_member_sees_no_other_people_and_no_keys(ctest_t *test) {
    static const char expected_people[] =
        "1 person.\n"
        "Person 2: member, in 1 team.\n"
        "  project 70 since 2026-12-23 10:00 UTC, taken in by person 1\n";
    access_view_bench_load_fixture();
    access_view_bench_ask_list(ACCESS_TOOL_PEOPLE_LIST, 2, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(expected_people, false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_KEYS_LIST, 2, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is("0 keys.\n", false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_OPENERS_LIST, 2, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is("0 openers.\n", false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_INVITATIONS_LIST, 2, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is("0 open invitations.\n", false, 77));
}

static void t_an_agent_sees_no_row(ctest_t *test) {
    static const uint16_t tools[8] = {0, 1, 2, 9, 11, 13, 15, 16};
    static const char *const empty[8] = {
        "0 people.\n", "0 projects.\n", "0 open invitations.\n", "0 passkeys of yours.\n",
        "0 sessions of yours.\n", "0 acts waiting.\n", "0 keys.\n", "0 openers.\n",
    };
    access_view_bench_load_fixture();
    for (uint32_t index = 0; index < 8u; index++) {
        access_view_bench_ask_list(tools[index], 1, CALL_CALLER_READER, 0);
        CHECK(test, access_view_bench_text_is(empty[index], false, 77));
    }
}

static void t_the_team_of_a_project_is_the_same_from_both_sides(ctest_t *test) {
    static const char owner_teams[] =
        "2 projects.\n"
        "Project 70: 2 people.\n"
        "  person 2 since 2026-12-23 10:00 UTC, taken in by person 1\n"
        "  person 5 since 2026-12-23 10:00 UTC, taken in by person 3\n"
        "Project 80: 1 person.\n"
        "  person 5 since 2026-12-23 10:00 UTC, by act 902\n"
        "Every owner belongs to every team.\n";
    static const char five_teams[] =
        "2 projects.\n"
        "Project 70: 1 person.\n"
        "  person 5 since 2026-12-23 10:00 UTC, taken in by person 3\n"
        "Project 80: 1 person.\n"
        "  person 5 since 2026-12-23 10:00 UTC, by act 902\n";
    static const char two_teams[] =
        "1 project.\n"
        "Project 70: 1 person.\n"
        "  person 2 since 2026-12-23 10:00 UTC, taken in by person 1\n";
    access_view_bench_load_fixture();
    access_view_bench_ask_list(ACCESS_TOOL_TEAMS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(owner_teams, false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_TEAMS_LIST, 5, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(five_teams, false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_TEAMS_LIST, 2, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(two_teams, false, 77));
}

static void t_who_left_and_came_back_has_the_new_owner(ctest_t *test) {
    people_team_left left = {.person = 5, .project = 70};
    acts_accepted accepted = {.act = 950, .reference = access_view_bench_ref(5, 70), .person = 1, .kind = ACTS_INTO_TEAM};
    static const char expected[] =
        "1 person.\n"
        "Person 5: member, in 2 teams.\n"
        "  project 70 since 2026-12-23 10:00 UTC, taken in by person 1\n"
        "  project 80 since 2026-12-23 10:00 UTC, by act 901\n";
    static const char expected_old_act[] =
        "1 person.\n"
        "Person 5: member, in 2 teams.\n"
        "  project 70 since 2026-12-23 10:00 UTC, by act 901\n"
        "  project 80 since 2026-12-23 10:00 UTC, by act 902\n";
    access_view_bench_load_fixture();
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_TEAM_LEFT, 40, 0, &left);
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ACCEPTED, 41, 0, &accepted);
    access_view_bench_get_world()->teams.rows[1].act = 950;
    access_view_bench_get_world()->teams.rows[2].act = 901;
    access_view_bench_ask_list(ACCESS_TOOL_PEOPLE_LIST, 5, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(expected, false, 77));
    access_view_bench_get_world()->teams.rows[1].act = 901;
    access_view_bench_get_world()->teams.rows[2].act = 902;
    access_view_bench_ask_list(ACCESS_TOOL_PEOPLE_LIST, 5, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(expected_old_act, false, 77));
}

static void t_the_first_goes_when_all_1024_are_taken(ctest_t *test) {
    access_view_bench_reset();
    for (uint32_t index = 1; index <= 1025u; index++) {
        acts_accepted accepted = {.act = index, .reference = index, .person = 1, .kind = ACTS_INTO_TEAM};
        access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ACCEPTED, index, 0, &accepted);
    }
    CHECK_EQ_U64(test, access_view_bench_get_world()->own.taken.count, 1024u);
    CHECK_EQ_U64(test, access_view_bench_get_world()->own.taken.rows[0].reference, 2u);
    CHECK_EQ_U64(test, access_view_bench_get_world()->own.taken.rows[1023].reference, 1025u);
    acts_accepted again = {.act = 2000, .reference = 2, .person = 9, .kind = ACTS_INTO_TEAM};
    access_view_bench_feed(ACCESS_VIEW_BENCH_SLOT_ACTS_ACCEPTED, 2000, 0, &again);
    CHECK_EQ_U64(test, access_view_bench_get_world()->own.taken.count, 1024u);
    CHECK_EQ_U64(test, access_view_bench_get_world()->own.taken.rows[0].reference, 2u);
    CHECK_EQ_U64(test, access_view_bench_get_world()->own.taken.rows[0].by_person, 9u);
}

static void t_an_invitation_that_is_over_is_not_there(ctest_t *test) {
    access_view_bench_load_fixture();
    access_view_bench_ask_list(ACCESS_TOOL_INVITATIONS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(
        "1 open invitation.\nInvitation 4: made by person 1, good until 2026-12-30 10:00 UTC.\n", false, 77));
    access_view_bench_set_time(INT64_MIN);
    access_view_bench_ask_list(ACCESS_TOOL_INVITATIONS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(
        "2 open invitations.\nInvitation 4: made by person 1, good until 2026-12-30 10:00 UTC.\n"
        "Invitation 6: made by person 1, good until 2026-12-24 10:00 UTC.\n", false, 77));
}

static void t_an_owner_sees_only_own_passkeys_and_sessions(ctest_t *test) {
    static const char keys_one[] =
        "2 passkeys of yours.\n"
        "Passkey 10: last used 2026-12-23 10:00 UTC.\n"
        "Passkey 11: last used 2026-12-23 10:00 UTC.\n";
    static const char keys_five[] =
        "2 passkeys of yours.\n"
        "Passkey 50: last used 2026-12-23 10:00 UTC.\n"
        "Passkey 51: not used yet.\n";
    access_view_bench_load_fixture();
    access_view_bench_get_world()->sessions.rows[2] = (passkeys_session){
        .until_us = ACCESS_VIEW_BENCH_T0, .session = 12, .person = 1, .key = 10, .kind = PASSKEYS_BROWSER};
    access_view_bench_get_world()->sessions.count = 3;
    access_view_bench_ask_list(ACCESS_TOOL_PASSKEYS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(keys_one, false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_SESSIONS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(
        "1 session of yours.\nSession 9: browser, passkey 10, until 2026-12-30 10:00 UTC.\n", false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_PASSKEYS_LIST, 5, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(keys_five, false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_SESSIONS_LIST, 5, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(
        "1 session of yours.\nSession 8: browser, passkey 50, until 2026-12-30 10:00 UTC.\n", false, 77));
    access_view_bench_set_time(INT64_MIN);
    access_view_bench_ask_list(ACCESS_TOOL_SESSIONS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is("0 sessions of yours.\n", false, 77));
}

static void t_after_the_last_there_is_only_the_head(ctest_t *test) {
    access_view_bench_load_fixture();
    access_view_bench_ask_list(ACCESS_TOOL_PEOPLE_LIST, 1, CALL_CALLER_PERSON, 70);
    CHECK(test, access_view_bench_text_is("6 people.\n", false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_PEOPLE_LIST, 1, CALL_CALLER_PERSON, INT64_MAX);
    CHECK(test, access_view_bench_text_is("6 people.\n", false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_TEAMS_LIST, 1, CALL_CALLER_PERSON, 80);
    CHECK(test, access_view_bench_text_is("2 projects.\n", false, 77));
}

static void t_every_session_says_where_it_is(ctest_t *test) {
    static const char expected[] =
        "3 sessions of yours.\n"
        "Session 100: browser, passkey 10, until 2026-12-30 10:00 UTC.\n"
        "Session 101: window, passkey 10, until 2026-12-30 10:00 UTC.\n"
        "Session 102: program, passkey 10, until 2026-12-30 10:00 UTC.\n";
    static const uint8_t kinds[3] = {PASSKEYS_BROWSER, PASSKEYS_WINDOW, 3};
    access_view_bench_load_fixture();
    access_view_bench_fill_sessions(3, 100);
    for (uint32_t index = 0; index < 3u; index++) access_view_bench_get_world()->sessions.rows[index].kind = kinds[index];
    access_view_bench_ask_list(ACCESS_TOOL_SESSIONS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(expected, false, 77));
}

typedef struct cut_list {
    const char *head;
    const char *first;
    const char *last;
    const char *more;
    uint64_t number;
    uint32_t shown;
} cut_list;

static bool list_is_cut(const cut_list *list) {
    core_buf_t buffer;
    (void)core_buf_init(&buffer, g_expected, sizeof g_expected);
    core_buf_put_str(&buffer, core_str_from_cstr(list->head));
    for (uint32_t index = 0; index < list->shown; index++) {
        core_buf_put_str(&buffer, core_str_from_cstr(list->first));
        core_buf_put_u64(&buffer, list->number + index);
        core_buf_put_str(&buffer, core_str_from_cstr(list->last));
    }
    core_buf_put_str(&buffer, core_str_from_cstr(list->more));
    return access_view_bench_text_is(core_buf_cstr(&buffer), false, 77);
}

static void t_what_has_no_room_is_counted(ctest_t *test) {
    static const cut_list sessions = {.head = "400 sessions of yours.\n", .first = "Session ",
                                      .last = ": browser, passkey 10, until 2026-12-30 10:00 UTC.\n",
                                      .more = "15 more are not shown.\n", .number = 100, .shown = 385};
    static const cut_list passkeys = {.head = "512 passkeys of yours.\n", .first = "Passkey ",
                                      .last = ": last used 2026-12-24 10:00 UTC.\n",
                                      .more = "53 more are not shown.\n", .number = 4000000000, .shown = 459};
    access_view_bench_world *world = access_view_bench_get_world();
    access_view_bench_load_fixture();
    access_view_bench_fill_sessions(400, 100);
    access_view_bench_ask_list(ACCESS_TOOL_SESSIONS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, list_is_cut(&sessions));
    world->keys.count = PASSKEYS_KEYS_MOST;
    for (uint32_t index = 0; index < PASSKEYS_KEYS_MOST; index++) {
        world->keys.rows[index] = (passkeys_key){.used_us = ACCESS_VIEW_BENCH_T0, .key = 4000000000u + index, .person = 1};
    }
    access_view_bench_ask_list(ACCESS_TOOL_PASSKEYS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, list_is_cut(&passkeys));
}

static void load_full_teams(void) {
    access_view_bench_world *world = access_view_bench_get_world();
    access_view_bench_reset();
    world->members.count = 128;
    world->members.rows[0] = (people_person){.person = 1, .owner = 1};
    world->teams.count = 1016;
    for (uint32_t index = 0; index < 127u; index++) world->members.rows[index + 1u].person = 101u + index;
    for (uint32_t index = 0; index < 1016u; index++) {
        world->teams.rows[index] = (people_team_row){.since_us = ACCESS_VIEW_BENCH_T0 - ACCESS_VIEW_BENCH_DAY, .act = 900,
                                                     .person = 101u + index / 8u, .project = 11u + index % 8u};
    }
}

static void t_a_long_page_names_where_to_go_on(ctest_t *test) {
    load_full_teams();
    access_view_bench_ask_list(ACCESS_TOOL_PEOPLE_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_page_is("128 people.\nPerson 1: owner, in every team.\nPerson 101: member, in 8 teams.\n",
                                          "  project 18 since 2026-12-23 10:00 UTC, by act 900\n74 more; ask again with after 153.\n"));
    access_view_bench_ask_list(ACCESS_TOOL_PEOPLE_LIST, 1, CALL_CALLER_PERSON, 153);
    CHECK(test, access_view_bench_page_is("128 people.\nPerson 154: member, in 8 teams.\n", "\n21 more; ask again with after 206.\n"));
    access_view_bench_ask_list(ACCESS_TOOL_PEOPLE_LIST, 1, CALL_CALLER_PERSON, 206);
    CHECK(test, access_view_bench_page_is("128 people.\nPerson 207: member, in 8 teams.\n", ", by act 900\n"));
    access_view_bench_ask_list(ACCESS_TOOL_TEAMS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_page_is("8 projects.\nProject 11: 127 people.\n  person 101 since ",
                                          "Every owner belongs to every team.\n5 more; ask again with after 13.\n"));
    access_view_bench_ask_list(ACCESS_TOOL_TEAMS_LIST, 1, CALL_CALLER_PERSON, 13);
    CHECK(test, access_view_bench_page_is("8 projects.\nProject 14: 127 people.\n", "\n2 more; ask again with after 16.\n"));
}

CTEST_SUITE("access_view_people",
            {"an_owner_sees_all_people_in_order", t_an_owner_sees_all_people_in_order},
            {"a_member_sees_no_other_people_and_no_keys", t_a_member_sees_no_other_people_and_no_keys},
            {"an_agent_sees_no_row", t_an_agent_sees_no_row},
            {"the_team_of_a_project_is_the_same_from_both_sides", t_the_team_of_a_project_is_the_same_from_both_sides},
            {"who_left_and_came_back_has_the_new_owner", t_who_left_and_came_back_has_the_new_owner},
            {"the_first_goes_when_all_1024_are_taken", t_the_first_goes_when_all_1024_are_taken},
            {"an_invitation_that_is_over_is_not_there", t_an_invitation_that_is_over_is_not_there},
            {"an_owner_sees_only_own_passkeys_and_sessions", t_an_owner_sees_only_own_passkeys_and_sessions},
            {"after_the_last_there_is_only_the_head", t_after_the_last_there_is_only_the_head},
            {"every_session_says_where_it_is", t_every_session_says_where_it_is},
            {"what_has_no_room_is_counted", t_what_has_no_room_is_counted},
            {"a_long_page_names_where_to_go_on", t_a_long_page_names_where_to_go_on})
