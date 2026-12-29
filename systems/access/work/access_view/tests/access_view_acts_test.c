#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/access/work/access_view/tests/access_view_bench.h"

static char g_expected[ROWS_TEXT_MAX];

static void t_a_question_and_its_act_are_one_entry(ctest_t *test) {
    static const char owner_acts[] =
        "3 acts waiting.\n"
        "Act 500 (money limit), asked by person 2, until 2026-12-25 10:00 UTC, page /door/act/500:\n"
        "  Up to 20 euros in December.\n"
        "Act 502 (new version), asked by an agent of person 5, until 2026-12-25 10:00 UTC, page /door/act/502:\n"
        "  Version 7 of project 70 for everybody.\n"
        "Act 503 (machine out), asked by person 1, until 2026-12-25 10:00 UTC, page /door/act/503:\n"
        "  Opener 4, machine 14, is taken out because it is gone.\n"
        "  has the yes of person 1\n";
    static const char two_acts[] =
        "2 acts waiting.\n"
        "Act 500 (money limit), asked by person 2, until 2026-12-25 10:00 UTC, page /door/act/500:\n"
        "  Up to 20 euros in December.\n"
        "Act 502 (new version), asked by an agent of person 5, until 2026-12-25 10:00 UTC, page /door/act/502:\n"
        "  Version 7 of project 70 for everybody.\n";
    access_view_bench_load_fixture();
    access_view_bench_ask_list(ACCESS_TOOL_ACTS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(owner_acts, false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_ACTS_LIST, 2, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(two_acts, false, 77));
}

static void t_a_project_is_not_a_person(ctest_t *test) {
    static const char five_acts[] =
        "1 act waiting.\n"
        "Act 502 (new version), asked by an agent of person 5, until 2026-12-25 10:00 UTC, page /door/act/502:\n"
        "  Version 7 of project 70 for everybody.\n";
    access_view_bench_load_fixture();
    access_view_bench_ask_list(ACCESS_TOOL_ACTS_LIST, 70, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is("0 acts waiting.\n", false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_ACTS_LIST, 5, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(five_acts, false, 77));
    access_view_bench_ask_list(ACCESS_TOOL_ACTS_LIST, 3, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is("0 acts waiting.\n", false, 77));
}

static void t_an_agent_as_asker_is_named(ctest_t *test) {
    static const char expected[] =
        "1 act waiting.\n"
        "Act 502 (new version), asked by an agent of person 5, until 2026-12-25 10:00 UTC, page /door/act/502:\n"
        "  Version 7 of project 70 for everybody.\n";
    access_view_bench_load_fixture();
    access_view_bench_ask_list(ACCESS_TOOL_ACTS_LIST, 5, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(expected, false, 77));
}

static bool one_act_is(const char *kind, const char *asker) {
    core_buf_t buffer;
    (void)core_buf_init(&buffer, g_expected, sizeof g_expected);
    core_buf_put_str(&buffer, core_str_from_cstr("1 act waiting.\nAct 500 ("));
    core_buf_put_str(&buffer, core_str_from_cstr(kind));
    core_buf_put_str(&buffer, core_str_from_cstr("), asked by "));
    core_buf_put_str(&buffer, core_str_from_cstr(asker));
    core_buf_put_str(&buffer, core_str_from_cstr(", until 2026-12-25 10:00 UTC, page /door/act/500:\n  Up to 20 euros in December.\n"));
    access_view_bench_ask_list(ACCESS_TOOL_ACTS_LIST, 1, CALL_CALLER_PERSON, 0);
    return access_view_bench_text_is(core_buf_cstr(&buffer), false, 77);
}

static void t_every_kind_of_act_has_its_name(ctest_t *test) {
    static const struct {
        uint16_t kind;
        const char *name;
    } cases[] = {
        {ACTS_NEW_VERSION, "new version"},
        {ACTS_KEY, "key"},
        {ACTS_MACHINE_IN, "machine in"},
        {ACTS_MACHINE_OUT, "machine out"},
        {ACTS_NEW_OWNER, "new owner"},
        {ACTS_NEW_PASSKEY, "new passkey"},
        {ACTS_DELETE, "delete"},
        {ACTS_STANDING_YES, "standing yes"},
        {ACTS_MONEY_LIMIT, "money limit"},
        {ACTS_PAPER_OPENER, "paper opener"},
        {ACTS_INTO_TEAM, "into a team"},
        {ACTS_FAULT_WITHOUT_GUARD, "fault without a guard"},
        {0, "kind 0"},
        {13, "kind 13"},
    };
    access_view_bench_load_fixture();
    access_view_bench_get_world()->waiting.count = 1;
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        access_view_bench_get_world()->waiting.rows[0].kind = cases[index].kind;
        CHECK(test, one_act_is(cases[index].name, "person 2"));
    }
}

static void t_every_asker_has_its_words(ctest_t *test) {
    static const struct {
        uint8_t asker_class;
        uint32_t asker;
        const char *words;
    } cases[] = {
        {ACTS_ASKER_PERSON, 2, "person 2"},
        {ACTS_ASKER_AGENT, 5, "an agent of person 5"},
        {ACTS_ASKER_AGENT, 0, "an agent"},
        {ACTS_ASKER_MACHINE, 12, "a machine"},
        {0, 2, "somebody"},
        {4, 2, "somebody"},
    };
    access_view_bench_load_fixture();
    access_view_bench_get_world()->waiting.count = 1;
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        access_view_bench_get_world()->waiting.rows[0].asker_class = cases[index].asker_class;
        access_view_bench_get_world()->waiting.rows[0].asker = cases[index].asker;
        CHECK(test, one_act_is("money limit", cases[index].words));
    }
}

static size_t put_long_act(core_buf_t *buffer, uint64_t act) {
    size_t before = core_buf_len(buffer);
    core_buf_put_str(buffer, core_str_from_cstr("Act "));
    core_buf_put_u64(buffer, act);
    core_buf_put_str(buffer, core_str_from_cstr(" (new owner), asked by person 1, until 2026-12-25 10:00 UTC, page /door/act/"));
    core_buf_put_u64(buffer, act);
    core_buf_put_str(buffer, core_str_from_cstr(":\n  "));
    for (uint32_t index = 0; index < 2048u; index++) core_buf_put_char(buffer, 'x');
    core_buf_put_char(buffer, '\n');
    return core_buf_len(buffer) - before;
}

static void t_the_whole_text_of_an_act_and_the_budget(ctest_t *test) {
    static const uint64_t last_acts[6] = {610, 621, 632, 643, 654, 663};
    static const char *const more[6] = {
        "53 more; ask again with after 610.\n", "42 more; ask again with after 621.\n", "31 more; ask again with after 632.\n",
        "20 more; ask again with after 643.\n", "9 more; ask again with after 654.\n", "",
    };
    uint64_t act = 600;
    access_view_bench_load_fixture();
    access_view_bench_fill_long_acts(64, 600, 2048);
    for (uint32_t page = 0; page < 6u; page++) {
        core_buf_t buffer;
        access_view_bench_ask_list(ACCESS_TOOL_ACTS_LIST, 1, CALL_CALLER_PERSON, page == 0u ? 0u : act - 1u);
        (void)core_buf_init(&buffer, g_expected, sizeof g_expected);
        core_buf_put_str(&buffer, core_str_from_cstr("64 acts waiting.\n"));
        for (; act <= last_acts[page]; act++) CHECK_EQ_U64(test, put_long_act(&buffer, act), 2139u);
        core_buf_put_str(&buffer, core_str_from_cstr(more[page]));
        CHECK(test, core_buf_len(&buffer) <= ACCESS_VIEW_TEXT_BUDGET);
        CHECK(test, access_view_bench_text_is(core_buf_cstr(&buffer), false, 77));
    }
    CHECK_EQ_U64(test, act, 664u);
}

static void t_moments_are_in_utc(ctest_t *test) {
    access_view_bench_load_fixture();
    access_view_bench_get_world()->invites.count = 4;
    access_view_bench_get_world()->invites.rows[0] = (people_invite){.until_us = 1782900000000000, .invite = 1, .by_person = 1};
    access_view_bench_get_world()->invites.rows[1] = (people_invite){.until_us = 1782896700000000, .invite = 2, .by_person = 1};
    access_view_bench_get_world()->invites.rows[2] = (people_invite){.until_us = -1, .invite = 3, .by_person = 1};
    access_view_bench_get_world()->invites.rows[3] = (people_invite){.until_us = INT64_MAX, .invite = 4, .by_person = 1};
    access_view_bench_set_time(INT64_MIN);
    access_view_bench_ask_list(ACCESS_TOOL_INVITATIONS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(
        "4 open invitations.\n"
        "Invitation 1: made by person 1, good until 2026-07-01 10:00 UTC.\n"
        "Invitation 2: made by person 1, good until 2026-07-01 09:05 UTC.\n"
        "Invitation 3: made by person 1, good until an unknown time.\n"
        "Invitation 4: made by person 1, good until an unknown time.\n", false, 77));
    access_view_bench_get_world()->invites.count = 1;
    access_view_bench_get_world()->invites.rows[0] = (people_invite){.until_us = INT64_MIN, .invite = 5, .by_person = 1};
    access_view_bench_ask_list(ACCESS_TOOL_INVITATIONS_LIST, 1, CALL_CALLER_PERSON, 0);
    CHECK(test, access_view_bench_text_is(
        "1 open invitation.\nInvitation 5: made by person 1, good until an unknown time.\n", false, 77));
}

CTEST_SUITE("access_view_acts",
            {"a_question_and_its_act_are_one_entry", t_a_question_and_its_act_are_one_entry},
            {"a_project_is_not_a_person", t_a_project_is_not_a_person},
            {"an_agent_as_asker_is_named", t_an_agent_as_asker_is_named},
            {"every_kind_of_act_has_its_name", t_every_kind_of_act_has_its_name},
            {"every_asker_has_its_words", t_every_asker_has_its_words},
            {"the_whole_text_of_an_act_and_the_budget", t_the_whole_text_of_an_act_and_the_budget},
            {"moments_are_in_utc", t_moments_are_in_utc})
