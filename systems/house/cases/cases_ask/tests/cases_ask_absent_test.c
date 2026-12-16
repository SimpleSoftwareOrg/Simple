#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"

enum { MARKERS = 8, CALLERS = 3, WATCHED = 2, WANTED_ROOM = 128 };

typedef struct ask_row {
    const char *arguments;
    bool names_it;
    bool profile_first;
} ask_row;

static const ask_row rows_of_tools[CASES_TOOLS] = {
    [CASES_TOOL_OPEN] = {.arguments = "{\"title\":\"Other\",\"place\":\"inside\"}"},
    [CASES_TOOL_GET] = {.arguments = "{\"case\":#}"},
    [CASES_TOOL_LIST] = {.arguments = "{}"},
    [CASES_TOOL_GRANT] = {.arguments = "{\"case\":#,\"person\":2,\"level\":\"view\"}"},
    [CASES_TOOL_REVOKE] = {.arguments = "{\"case\":#,\"person\":2}"},
    [CASES_TOOL_STATUS] = {.arguments = "{}"},
    [CASES_TOOL_SET_PERSON] = {.arguments = "{\"profile\":#,\"alias\":\"guest-c\"}", .names_it = true, .profile_first = true},
    [CASES_TOOL_PERSON] = {.arguments = "{\"profile\":#}", .names_it = true, .profile_first = true},
    [CASES_TOOL_PEOPLE] = {.arguments = "{}"},
    [CASES_TOOL_ROLE] = {.arguments = "{\"case\":#,\"profile\":#,\"role\":\"none\"}", .names_it = true},
    [CASES_TOOL_RELATE] = {.arguments = "{\"case\":#,\"other\":9}"},
    [CASES_TOOL_ENTRY] = {.arguments = "{\"case\":#,\"text\":\"Seen.\"}"},
    [CASES_TOOL_ENTRIES] = {.arguments = "{\"case\":#}"},
    [CASES_TOOL_ACTION] = {.arguments = "{\"case\":#,\"what\":\"Ring\"}"},
    [CASES_TOOL_DONE] = {.arguments = "{\"case\":#,\"number\":1}"},
    [CASES_TOOL_OUTCOME] = {.arguments = "{\"case\":#,\"profile\":#,\"outcome\":\"reported\"}", .names_it = true},
    [CASES_TOOL_BANS] = {.arguments = "{}"},
    [CASES_TOOL_AUDIT] = {.arguments = "{}"},
    [CASES_TOOL_ERASE] = {.arguments = "{\"profile\":#,\"reason\":\"again\"}", .names_it = true, .profile_first = true},
};

static const char *const markers[MARKERS] = {"mark-alias", "mark-description", "mark-contacts", "mark-authority",
                                             "mark-reference", "witness", "banned", "2027-01-17"};
static const uint32_t callers[CALLERS] = {ASK_BENCH_OWNER, ASK_BENCH_STAFF, ASK_BENCH_OTHER};
static uint32_t case_a;
static uint32_t case_b;
static uint32_t marked;
static uint32_t kept;

static uint32_t new_profile(const char *arguments) {
    bool is_error = true;
    uint32_t profile = 0;
    if (ask_bench_ask_as(CASES_TOOL_SET_PERSON, ASK_BENCH_OWNER, arguments) != EVTEST_OK) return 0;
    profile = ask_bench_number_after(ask_bench_reply(&is_error), "Saved profile ");
    return !is_error && ask_bench_fold_outputs() == EVTEST_OK ? profile : 0u;
}

static bool owner_did(uint16_t tool, const char *pattern, uint32_t first, uint32_t second) {
    return ask_bench_did(tool, ASK_BENCH_OWNER, ask_bench_fill(pattern, first, second));
}

static bool linked(void) {
    return owner_did(CASES_TOOL_ROLE, "{\"case\":#,\"profile\":#,\"role\":\"witness\"}", case_a, marked) &&
           owner_did(CASES_TOOL_ROLE, "{\"case\":#,\"profile\":#,\"role\":\"reporter\"}", case_b, marked) &&
           owner_did(CASES_TOOL_ROLE, "{\"case\":#,\"profile\":#,\"role\":\"victim\"}", case_a, kept);
}

static bool filled(void) {
    return owner_did(CASES_TOOL_OUTCOME,
                     "{\"case\":#,\"profile\":#,\"outcome\":\"banned\",\"from\":\"2026-12-11\",\"until\":\"2027-01-17\","
                     "\"authority\":\"mark-authority\",\"reference\":\"mark-reference\"}",
                     case_a, marked) &&
           owner_did(CASES_TOOL_ENTRY, "{\"case\":#,\"text\":\"typed-entry about a guest\"}", case_a, 0) &&
           owner_did(CASES_TOOL_ACTION, "{\"case\":#,\"what\":\"typed-action\"}", case_a, 0) &&
           owner_did(CASES_TOOL_GRANT, "{\"case\":#,\"person\":2,\"level\":\"view\"}", case_a, 0) &&
           owner_did(CASES_TOOL_GRANT, "{\"case\":#,\"person\":4,\"level\":\"contribute\"}", case_a, 0);
}

static bool set_up(void) {
    if (!ask_bench_reset()) return false;
    case_a = ask_bench_open("{\"title\":\"Fight at the door\",\"place\":\"outside\"}");
    case_b = ask_bench_open("{\"title\":\"Spilled drink\",\"place\":\"inside\"}");
    marked = new_profile("{\"alias\":\"mark-alias\",\"description\":\"mark-description\",\"contacts\":\"mark-contacts\"}");
    kept = new_profile("{\"alias\":\"guest-b\"}");
    return marked != 0u && kept != 0u && linked() && filled();
}

static bool erased(void) {
    return owner_did(CASES_TOOL_ERASE, "{\"profile\":#,\"reason\":\"asked for\",\"confirm\":\"erase profile #\"}", marked, marked);
}

static const char *answer_of(uint16_t tool, uint32_t person, bool *is_error) {
    const ask_row *row = &rows_of_tools[tool];
    uint32_t first = row->profile_first ? marked : case_a;
    if (row->arguments == NULL) return NULL;
    if (ask_bench_ask_as(tool, person, ask_bench_fill(row->arguments, first, marked)) != EVTEST_OK) return NULL;
    return ask_bench_reply(is_error);
}

static const char *marker_in(const char *reply) {
    for (uint32_t index = 0; index < MARKERS; index++) {
        if (strstr(reply, markers[index]) != NULL) return markers[index];
    }
    return "";
}

static void t_every_marker_is_shown_before_the_erase(ctest_t *test) {
    bool shown[MARKERS] = {false};
    CHECK(test, set_up());
    for (uint16_t tool = 0; tool < CASES_TOOLS; tool++) {
        bool is_error = true;
        const char *reply = answer_of(tool, ASK_BENCH_OWNER, &is_error);
        CHECK(test, reply != NULL);
        for (uint32_t index = 0; index < MARKERS && reply != NULL; index++) shown[index] |= strstr(reply, markers[index]) != NULL;
    }
    for (uint32_t index = 0; index < MARKERS; index++) CHECK(test, shown[index]);
}

static void check_absent(ctest_t *test, uint16_t tool, uint32_t person) {
    bool is_error = false;
    const char *reply = answer_of(tool, person, &is_error);
    CHECK(test, reply != NULL);
    if (reply == NULL) return;
    CHECK_EQ_STR(test, marker_in(reply), "");
    if (rows_of_tools[tool].names_it) {
        CHECK(test, is_error);
        CHECK_EQ_U64(test, ask_bench_outputs(), WATCHED);
    } else if (tool != CASES_TOOL_AUDIT) {
        CHECK(test, strstr(reply, ask_bench_fill("profile #", marked, 0)) == NULL);
    }
}

static void t_no_answer_of_any_tool_shows_an_erased_person(ctest_t *test) {
    CHECK(test, set_up());
    CHECK(test, erased());
    for (uint16_t tool = 0; tool < CASES_TOOLS; tool++) {
        for (uint32_t index = 0; index < CALLERS; index++) check_absent(test, tool, callers[index]);
    }
}

static bool answer_has(uint16_t tool, uint32_t person, const char *text) {
    char wanted[WANTED_ROOM];
    bool is_error = true;
    const char *reply = NULL;
    (void)snprintf(wanted, sizeof wanted, "%s", text);
    reply = answer_of(tool, person, &is_error);
    return reply != NULL && !is_error && strstr(reply, wanted) != NULL;
}

static void t_a_case_keeps_only_the_count_and_what_was_typed(ctest_t *test) {
    CHECK(test, set_up());
    CHECK(test, erased());
    for (uint32_t index = 0; index < CALLERS; index++) {
        CHECK(test, answer_has(CASES_TOOL_GET, callers[index],
                               ask_bench_fill("\nPeople: 1 erased\n- guest-b (profile #): victim\nRelated cases: none\n", kept, 0)));
        CHECK(test, answer_has(CASES_TOOL_GET, callers[index], "\nActions:\n- 1. typed-action; open\nEntries: 1; "));
        CHECK(test, answer_has(CASES_TOOL_ENTRIES, callers[index], "typed-entry about a guest"));
    }
    CHECK(test, answer_has(CASES_TOOL_AUDIT, ASK_BENCH_OWNER, ask_bench_fill(" | set outcome | case # | profile # | allowed\n", case_a, marked)));
}

static void t_a_list_counts_only_the_cases_the_caller_may_see(ctest_t *test) {
    CHECK(test, set_up());
    CHECK(test, answer_has(CASES_TOOL_PEOPLE, ASK_BENCH_OWNER, "mark-alias (cases: 2)\n"));
    CHECK(test, answer_has(CASES_TOOL_PEOPLE, ASK_BENCH_STAFF, "mark-alias (cases: 1)\n"));
    CHECK(test, answer_has(CASES_TOOL_PERSON, ASK_BENCH_STAFF, ask_bench_fill("\nCases:\n- case #: witness; outcome: banned", case_a, 0)));
    CHECK(test, !answer_has(CASES_TOOL_PERSON, ASK_BENCH_STAFF, "reporter"));
    CHECK(test, owner_did(CASES_TOOL_ERASE, "{\"case\":#,\"reason\":\"asked for\",\"confirm\":\"erase case #\"}", case_b, case_b));
    CHECK(test, answer_has(CASES_TOOL_PEOPLE, ASK_BENCH_OWNER, "mark-alias (cases: 1)\n"));
}

CTEST_SUITE("cases_ask_absent", {"every_marker_is_shown_before_the_erase", t_every_marker_is_shown_before_the_erase},
            {"no_answer_of_any_tool_shows_an_erased_person", t_no_answer_of_any_tool_shows_an_erased_person},
            {"a_case_keeps_only_the_count_and_what_was_typed", t_a_case_keeps_only_the_count_and_what_was_typed},
            {"a_list_counts_only_the_cases_the_caller_may_see", t_a_list_counts_only_the_cases_the_caller_may_see})
