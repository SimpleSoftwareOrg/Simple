#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/shared/house_access/house_access.h"

enum { ARGS_ROOM = 256 };

static const char fight[] = "{\"title\":\"Fight at the door\",\"place\":\"outside\"}";
static char args[ARGS_ROOM];

static const char *with(const char *name, uint32_t number, const char *rest) {
    (void)snprintf(args, sizeof args, "{\"%s\":%u%s}", name, (unsigned)number, rest);
    return args;
}

static bool reply_has(const char *text) {
    bool is_error = true;
    const char *reply = ask_bench_reply(&is_error);
    return reply != NULL && !is_error && strstr(reply, text) != NULL;
}

static void asked(ctest_t *test, uint16_t tool, uint32_t person, const char *arguments) {
    CHECK_EQ_I64(test, ask_bench_ask_as(tool, person, arguments), EVTEST_OK);
}

static void t_the_audit_shows_an_allowed_call_and_keeps_refusals_apart(ctest_t *test) {
    uint32_t case_id = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    asked(test, CASES_TOOL_GET, ASK_BENCH_STAFF, with("case", case_id, ""));
    CHECK_EQ_I64(test, ask_bench_fold_outputs(), EVTEST_OK);
    asked(test, CASES_TOOL_AUDIT, ASK_BENCH_OWNER, "{}");
    CHECK(test, reply_has(" | owner-a | open | "));
    CHECK(test, reply_has("Showing 1 of 1 audit rows, newest first.\nAllowed calls since "));
    CHECK(test, reply_has("; 0 older entries are kept in the log.\n"));
    CHECK(test, !reply_has("staff-a"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_AUDIT, CASES_SEEN_ALLOWED, 0, 1));
    asked(test, CASES_TOOL_AUDIT, ASK_BENCH_OWNER, "{\"show\":\"refused\"}");
    CHECK(test, reply_has(" | staff-a | get | case "));
    CHECK(test, reply_has(" | refused\n"));
}

static void t_the_audit_of_one_case_says_what_it_leaves_out(ctest_t *test) {
    uint32_t case_id = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    asked(test, CASES_TOOL_AUDIT, ASK_BENCH_OWNER, with("case", case_id, ""));
    CHECK(test, reply_has("; 0 older entries are kept in the log, 0 of them of this case.\n"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_AUDIT, CASES_SEEN_ALLOWED, case_id, 1));
    asked(test, CASES_TOOL_AUDIT, ASK_BENCH_OWNER, with("case", case_id + 1u, ""));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_AUDIT, CASES_SEEN_NOT_FOUND, case_id + 1u, 0));
}

static void t_the_audit_is_for_owners_only(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_refused_is(CASES_TOOL_AUDIT, ASK_BENCH_STAFF, "{}", "Refused: you may not do this; nothing was shown or changed.\n"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_AUDIT, CASES_SEEN_REFUSED, 0, 0));
    asked(test, CASES_TOOL_AUDIT, ASK_BENCH_STAFF, with("case", 9u, ""));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_AUDIT, CASES_SEEN_REFUSED, 9u, 0));
}

static void file_seen(uint32_t person, uint8_t act, uint8_t why) {
    cases_media_seen seen = {.conn = 5, .person = person, .media = 70, .owner = 9, .owner_kind = CASES_OWNER_CASE, .act = act,
                             .why = why};
    testfit_sure(ask_bench_fold(CASES_MEDIA_SEEN, &seen, sizeof seen) == EVTEST_OK);
}

static void t_the_audit_shows_file_requests_and_why_one_was_refused(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    file_seen(ASK_BENCH_STAFF, CASES_MEDIA_GET, CASES_WHY_ALLOWED);
    file_seen(ASK_BENCH_STAFF, CASES_MEDIA_STORE, CASES_WHY_ALLOWED);
    file_seen(ASK_BENCH_OTHER, CASES_MEDIA_GET, CASES_WHY_NO_ACCESS);
    file_seen(0, CASES_MEDIA_GET, CASES_WHY_TWO_PEOPLE);
    file_seen(ASK_BENCH_OWNER, CASES_MEDIA_GET, CASES_WHY_ERASED);
    file_seen(ASK_BENCH_OWNER, CASES_MEDIA_ORIGINAL, CASES_WHY_ALLOWED);
    file_seen(ASK_BENCH_STAFF, CASES_MEDIA_ORIGINAL, CASES_WHY_NO_ACCESS);
    asked(test, CASES_TOOL_AUDIT, ASK_BENCH_OWNER, "{}");
    CHECK(test, reply_has(" | staff-a | media get | case 9 | file 70 | allowed\n"));
    CHECK(test, reply_has(" | staff-a | media attach | case 9 | file 70 | allowed\n"));
    CHECK(test, reply_has(" | owner-a | save original | case 9 | file 70 | allowed\n"));
    asked(test, CASES_TOOL_AUDIT, ASK_BENCH_OWNER, "{\"show\":\"refused\"}");
    CHECK(test, reply_has(" | staff-a | save original | case 9 | file 70 | refused: no access\n"));
    CHECK(test, reply_has(" | staff-b | media get | case 9 | file 70 | refused: no access\n"));
    CHECK(test, reply_has(" | case 9 | file 70 | refused: more than one person has the email\n"));
    CHECK(test, reply_has(" | owner-a | media get | case 9 | file 70 | refused: erased\n"));
}

CTEST_SUITE("cases_ask_audit",
            {"the_audit_shows_an_allowed_call_and_keeps_refusals_apart", t_the_audit_shows_an_allowed_call_and_keeps_refusals_apart},
            {"the_audit_of_one_case_says_what_it_leaves_out", t_the_audit_of_one_case_says_what_it_leaves_out},
            {"the_audit_is_for_owners_only", t_the_audit_is_for_owners_only},
            {"the_audit_shows_file_requests_and_why_one_was_refused", t_the_audit_shows_file_requests_and_why_one_was_refused})
