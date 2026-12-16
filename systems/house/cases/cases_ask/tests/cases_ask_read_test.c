#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/shared/house_access/house_access.h"

static const char fight[] = "{\"title\":\"Fight at the door\",\"place\":\"outside\",\"description\":\"guest-a pushed guest-b.\\nDoor saw it.\"}";
static const char spill[] = "{\"title\":\"Spilled drink\",\"place\":\"inside\",\"assignee\":2}";
static const char other_version[] = "Refused: this tool is not in the version of the server that runs now; nothing was done.\n";
static const int64_t day_us = 86400000000;

static const char *ask_case(uint32_t case_id) {
    static char text[64];
    size_t used = strlen(ask_bench_join("{\"case\":", case_id, "}"));
    memcpy(text, ask_bench_join("{\"case\":", case_id, "}"), used + 1u);
    return text;
}

static uint32_t grant(uint32_t case_id, uint32_t person, const char *rest) {
    static char text[160];
    const char *built = ask_bench_join("{\"case\":", case_id, ",\"person\":");
    size_t used = strlen(built);
    memcpy(text, built, used + 1u);
    built = ask_bench_join(text, person, rest);
    if (ask_bench_ask_as(CASES_TOOL_GRANT, ASK_BENCH_OWNER, built) != EVTEST_OK || ask_bench_outputs() != 3u) return 0;
    return ask_bench_fold_outputs() == EVTEST_OK ? 1u : 0u;
}

static void t_an_owner_gets_the_whole_case_and_the_view_is_audited(ctest_t *test) {
    uint32_t case_id = 0;
    static char wanted[1024];
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    CHECK(test, grant(case_id, ASK_BENCH_STAFF, ",\"level\":\"view\",\"until\":\"2026-12-31\"}") == 1u);
    strcpy(wanted, ask_bench_join("Case ", case_id, ""));
    strcat(wanted, " (2026-001): Fight at the door\nStatus open; outside\nOpened 2026-12-11 16:40 by owner-a; changed "
                   "2026-12-11 16:40\nKept indefinitely; reason: legal evidence\nAccess: the owners\n- staff-a (person 2): view "
                   "until 2026-12-31\n\nguest-a pushed guest-b.\nDoor saw it.\n\nPeople: none\nRelated cases: none\nActions: none\n"
                   "Entries: 0; list_case_entries shows them.\nFiles: none\n");
    CHECK(test, ask_bench_answer_is(CASES_TOOL_GET, ASK_BENCH_OWNER, ask_case(case_id), wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GET, CASES_SEEN_ALLOWED, case_id, 1));
    CHECK_EQ_U64(test, ask_bench_outputs(), 2);
}

static void t_a_grantee_sees_the_case_without_its_number_or_other_grants(ctest_t *test) {
    uint32_t case_id = 0;
    static char wanted[1024];
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(spill);
    CHECK(test, grant(case_id, ASK_BENCH_STAFF, ",\"level\":\"contribute\"}") == 1u);
    CHECK(test, grant(case_id, ASK_BENCH_OTHER, ",\"level\":\"view\"}") == 1u);
    strcpy(wanted, ask_bench_join("Case ", case_id, ""));
    strcat(wanted, ": Spilled drink\nStatus open; inside\nOpened 2026-12-11 16:40 by owner-a; changed 2026-12-11 16:40; assigned to "
                   "staff-a\nKept indefinitely; reason: legal evidence\nYour access:\n- staff-a (person 2): contribute\nPeople: none\n"
                   "Related cases: none\nActions: none\nEntries: 0; list_case_entries shows them.\nFiles: none\n");
    CHECK(test, ask_bench_answer_is(CASES_TOOL_GET, ASK_BENCH_STAFF, ask_case(case_id), wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GET, CASES_SEEN_ALLOWED, case_id, 1));
}

static void t_no_access_and_no_case_read_the_same_but_audit_apart(ctest_t *test) {
    uint32_t case_id = 0;
    static char wanted[160];
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(spill);
    strcpy(wanted, ask_bench_join("Not found: there is no case ", case_id, " that you may see.\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GET, ASK_BENCH_STAFF, ask_case(case_id), wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GET, CASES_SEEN_REFUSED, case_id, 0));
    strcpy(wanted, ask_bench_join("Not found: there is no case ", case_id + 1u, " that you may see.\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GET, ASK_BENCH_STAFF, ask_case(case_id + 1u), wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GET, CASES_SEEN_NOT_FOUND, case_id + 1u, 0));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GET, ASK_BENCH_OWNER, ask_case(case_id + 1u), wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GET, CASES_SEEN_NOT_FOUND, case_id + 1u, 0));
}

static void t_a_grant_ends_after_its_last_day(ctest_t *test) {
    uint32_t case_id = 0;
    static char wanted[160];
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(spill);
    CHECK(test, grant(case_id, ASK_BENCH_STAFF, ",\"level\":\"view\",\"until\":\"2026-12-12\"}") == 1u);
    ask_bench_at(ask_bench_time_us + day_us);
    CHECK(test, ask_bench_ask_as(CASES_TOOL_GET, ASK_BENCH_STAFF, ask_case(case_id)) == EVTEST_OK);
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GET, CASES_SEEN_ALLOWED, case_id, 1));
    ask_bench_at(ask_bench_time_us + 2 * day_us);
    strcpy(wanted, ask_bench_join("Not found: there is no case ", case_id, " that you may see.\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GET, ASK_BENCH_STAFF, ask_case(case_id), wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GET, CASES_SEEN_REFUSED, case_id, 0));
}

static void t_an_owner_lists_every_case_newest_first(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    static char wanted[512];
    CHECK(test, ask_bench_reset());
    first = ask_bench_open(fight);
    second = ask_bench_open(spill);
    strcpy(wanted, ask_bench_join("- case ", second, " (2026-002), open, changed 2026-12-11: Spilled drink\n"));
    strcat(wanted, ask_bench_join("- case ", first, " (2026-001), open, changed 2026-12-11: Fight at the door\n"));
    strcat(wanted, "Showing 2 of 2 cases that you may see.\n");
    CHECK(test, ask_bench_answer_is(CASES_TOOL_LIST, ASK_BENCH_OWNER, "{}", wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_LIST, CASES_SEEN_ALLOWED, 0, 2));
}

static void t_staff_list_only_the_cases_granted_to_them(ctest_t *test) {
    uint32_t second = 0;
    static char wanted[512];
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_answer_is(CASES_TOOL_LIST, ASK_BENCH_STAFF, "{}", "No cases that you may see.\n"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_LIST, CASES_SEEN_ALLOWED, 0, 0));
    (void)ask_bench_open(fight);
    second = ask_bench_open(spill);
    CHECK(test, grant(second, ASK_BENCH_STAFF, ",\"level\":\"view\"}") == 1u);
    strcpy(wanted, ask_bench_join("- case ", second, ", open, changed 2026-12-11: Spilled drink\n"));
    strcat(wanted, "Showing 1 of 1 cases that you may see.\n");
    CHECK(test, ask_bench_answer_is(CASES_TOOL_LIST, ASK_BENCH_STAFF, "{}", wanted));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_LIST, CASES_SEEN_ALLOWED, 0, 1));
}

static bool reply_holds(const char *first, const char *second) {
    bool is_error = true;
    const char *reply = ask_bench_reply(&is_error);
    return reply != NULL && strstr(reply, first) != NULL && strstr(reply, second) != NULL;
}

static uint32_t open_many(uint32_t count) {
    uint32_t opened = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (ask_bench_open("{\"title\":\"T\",\"place\":\"inside\"}") != 0u) opened++;
    }
    return opened;
}

static void t_a_list_pages_by_50(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK_EQ_U64(test, open_many(51), 51);
    CHECK(test, ask_bench_ask_as(CASES_TOOL_LIST, ASK_BENCH_OWNER, "{}") == EVTEST_OK);
    CHECK(test, reply_holds("(2026-051)", "Showing 50 of 51 cases that you may see; ask list_cases with offset 50 for more."));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_LIST, CASES_SEEN_ALLOWED, 0, 50));
    CHECK(test, ask_bench_ask_as(CASES_TOOL_LIST, ASK_BENCH_OWNER, "{\"offset\":50}") == EVTEST_OK);
    CHECK(test, reply_holds("(2026-001)", "Showing 1 of 51 cases"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_LIST, ASK_BENCH_OWNER, "{\"offset\":2000}", "offset must be a number from 0 to 1024\n"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_LIST, CASES_SEEN_INVALID, 0, 0));
}

static void t_get_refuses_bad_arguments_as_invalid(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GET, ASK_BENCH_OWNER, "{}", "case is required\n"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GET, CASES_SEEN_INVALID, 0, 0));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GET, ASK_BENCH_OWNER, "{\"case\":\"x\"}", "case must be a case number such as 1234567\n"));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GET, ASK_BENCH_OWNER, "[1]",
                                 "Refused: the arguments must be one JSON object of at most 65,472 bytes; nothing was changed.\n"));
}

static void t_a_tool_of_another_version_is_refused_at_once(ctest_t *test) {
    static const uint16_t unknown[] = {CASES_TOOLS, CALL_TOOL_MAX};
    CHECK(test, ask_bench_reset());
    for (uint32_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) {
        bool is_error = false;
        const char *reply = NULL;
        CHECK_EQ_U64(test, ask_bench_ask_as(unknown[index], ASK_BENCH_OWNER, "{}"), EVTEST_OK);
        reply = ask_bench_reply(&is_error);
        CHECK(test, reply != NULL && strcmp(reply, other_version) == 0 && is_error);
        CHECK_EQ_U64(test, ask_bench_outputs(), 1);
    }
}

CTEST_SUITE("cases_ask_read",
            {"a_tool_of_another_version_is_refused_at_once", t_a_tool_of_another_version_is_refused_at_once},
            {"an_owner_gets_the_whole_case_and_the_view_is_audited", t_an_owner_gets_the_whole_case_and_the_view_is_audited},
            {"a_grantee_sees_the_case_without_its_number_or_other_grants",
             t_a_grantee_sees_the_case_without_its_number_or_other_grants},
            {"no_access_and_no_case_read_the_same_but_audit_apart", t_no_access_and_no_case_read_the_same_but_audit_apart},
            {"a_grant_ends_after_its_last_day", t_a_grant_ends_after_its_last_day},
            {"an_owner_lists_every_case_newest_first", t_an_owner_lists_every_case_newest_first},
            {"staff_list_only_the_cases_granted_to_them", t_staff_list_only_the_cases_granted_to_them},
            {"a_list_pages_by_50", t_a_list_pages_by_50},
            {"get_refuses_bad_arguments_as_invalid", t_get_refuses_bad_arguments_as_invalid})
