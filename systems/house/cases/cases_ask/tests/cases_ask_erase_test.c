#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/shared/house_access/house_access.h"

enum { ARGS_ROOM = 256 };

static const char fight[] = "{\"title\":\"Fight at the door\",\"place\":\"outside\"}";
static char args[ARGS_ROOM];

static const char *with(const char *name, uint32_t number, const char *rest) {
    (void)snprintf(args, sizeof args, "{\"%s\":%u%s}", name, (unsigned)number, rest);
    return args;
}

static const char *sure(const char *name, uint32_t number, const char *kind) {
    (void)snprintf(args, sizeof args, "{\"%s\":%u,\"reason\":\"opened by mistake\",\"confirm\":\"erase %s %u\"}", name, (unsigned)number,
                   kind, (unsigned)number);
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

static void t_an_erased_case_is_gone_from_every_read(ctest_t *test) {
    uint32_t case_id = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    asked(test, CASES_TOOL_ERASE, ASK_BENCH_OWNER, sure("case", case_id, "case"));
    CHECK(test, reply_has("No tool shows it any more and this cannot be undone; the record stays in the event log and its backups, and copies of its "
                          "files stay in the backups."));
    CHECK_EQ_U64(test, ask_bench_count_of(CASES_ERASED), 1);
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_ERASE, CASES_SEEN_ALLOWED, case_id, 1));
    CHECK_EQ_I64(test, ask_bench_fold_outputs(), EVTEST_OK);
    asked(test, CASES_TOOL_GET, ASK_BENCH_OWNER, with("case", case_id, ""));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GET, CASES_SEEN_NOT_FOUND, case_id, 0));
    CHECK(test, ask_bench_answer_is(CASES_TOOL_LIST, ASK_BENCH_OWNER, "{}", "No cases that you may see.\n"));
}

static void t_an_erased_profile_loses_its_texts(ctest_t *test) {
    bool is_error = true;
    uint32_t profile = 0;
    CHECK(test, ask_bench_reset());
    asked(test, CASES_TOOL_SET_PERSON, ASK_BENCH_OWNER, "{\"alias\":\"guest-a\"}");
    profile = ask_bench_number_after(ask_bench_reply(&is_error), "Saved profile ");
    CHECK_EQ_I64(test, ask_bench_fold_outputs(), EVTEST_OK);
    asked(test, CASES_TOOL_ERASE, ASK_BENCH_OWNER, sure("profile", profile, "profile"));
    CHECK(test, reply_has("Erased profile "));
    CHECK_EQ_I64(test, ask_bench_fold_outputs(), EVTEST_OK);
    CHECK_EQ_U64(test, ask_bench_people()->used, 0);
    CHECK_EQ_U64(test, ask_bench_people()->profiles[0].erased, 1);
}

static void t_an_erase_needs_an_owner_a_reason_and_one_target(ctest_t *test) {
    uint32_t case_id = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    asked(test, CASES_TOOL_ERASE, ASK_BENCH_STAFF, sure("case", case_id, "case"));
    CHECK_EQ_U64(test, ask_bench_count_of(CASES_ERASED), 0);
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_ERASE, CASES_SEEN_REFUSED, case_id, 0));
    asked(test, CASES_TOOL_ERASE, ASK_BENCH_OWNER, with("case", case_id, ""));
    CHECK_EQ_U64(test, ask_bench_count_of(CASES_ERASED), 0);
    asked(test, CASES_TOOL_ERASE, ASK_BENCH_OWNER, with("case", case_id, ",\"profile\":5,\"reason\":\"both\""));
    CHECK_EQ_U64(test, ask_bench_count_of(CASES_ERASED), 0);
    asked(test, CASES_TOOL_ERASE, ASK_BENCH_OWNER, "{\"reason\":\"neither\"}");
    CHECK_EQ_U64(test, ask_bench_count_of(CASES_ERASED), 0);
}

static void t_without_the_exact_confirmation_nothing_is_erased(ctest_t *test) {
    static const char *const wrong[] = {",\"reason\":\"old\"", ",\"reason\":\"old\",\"confirm\":\"yes\"",
                                        ",\"reason\":\"old\",\"confirm\":\"erase case 1\"", ",\"reason\":\"old\",\"confirm\":true"};
    uint32_t case_id = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    for (uint32_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        bool is_error = false;
        asked(test, CASES_TOOL_ERASE, ASK_BENCH_OWNER, with("case", case_id, wrong[index]));
        CHECK(test, ask_bench_reply(&is_error) != NULL && is_error);
        CHECK_EQ_U64(test, ask_bench_count_of(CASES_ERASED), 0);
        CHECK(test, ask_bench_seen_is(HOUSE_CASE_ERASE, CASES_SEEN_INVALID, case_id, 0));
    }
    asked(test, CASES_TOOL_ERASE, ASK_BENCH_OWNER, sure("case", case_id, "profile"));
    CHECK_EQ_U64(test, ask_bench_count_of(CASES_ERASED), 0);
    CHECK(test, ask_bench_answer_is(CASES_TOOL_LIST, ASK_BENCH_OWNER, "{}", "No cases that you may see.\n") == false);
}

CTEST_SUITE("cases_ask_erase", {"an_erased_case_is_gone_from_every_read", t_an_erased_case_is_gone_from_every_read},
            {"an_erased_profile_loses_its_texts", t_an_erased_profile_loses_its_texts},
            {"without_the_exact_confirmation_nothing_is_erased", t_without_the_exact_confirmation_nothing_is_erased},
            {"an_erase_needs_an_owner_a_reason_and_one_target", t_an_erase_needs_an_owner_a_reason_and_one_target})
