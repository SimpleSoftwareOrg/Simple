#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"
#include "systems/house/shared/house_access/house_access.h"

static const char outsider_text[] =
    "Refused: case files are for owners and the people they grant, signed in as a person; nothing was shown or changed.\n";
static const char fight[] = "{\"title\":\"Fight at the door\",\"place\":\"outside\",\"description\":\"guest-a pushed guest-b.\\nDoor saw it.\"}";

static bool opened_as_fight(const cases_keep_case *found) {
    if (found == NULL || found->opener != ASK_BENCH_OWNER || found->editor != ASK_BENCH_OWNER) return false;
    if (found->status != CASES_STATUS_OPEN || found->place != CASES_PLACE_OUTSIDE) return false;
    if (found->reason != CASES_REASON_LEGAL_EVIDENCE || found->number != 2026001u) return false;
    return found->opened_us == ask_bench_time_us && found->night == 0;
}

static void t_an_owner_opens_a_case_and_the_open_is_audited(ctest_t *test) {
    const cases_keep_case *found = NULL;
    cases_viewed seen;
    uint32_t case_id = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    CHECK(test, case_id != 0u);
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_CREATE, CASES_SEEN_ALLOWED, case_id, 0));
    CHECK(test, ask_bench_viewed(&seen) && seen.person == ASK_BENCH_OWNER);
    found = cases_keep_find(ask_bench_book(), case_id);
    CHECK(test, opened_as_fight(found));
}

static void t_the_reply_names_the_case_and_says_it_is_kept(ctest_t *test) {
    bool is_error = true;
    const char *reply = NULL;
    uint32_t case_id = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    reply = ask_bench_reply(&is_error);
    CHECK(test, !is_error);
    CHECK_EQ_STR(test, reply,
                 ask_bench_join("Opened case ", case_id,
                            " (2026-001): Fight at the door. It is kept indefinitely; every view and change is recorded in the "
                            "case audit. Use aliases in titles and descriptions, never real names.\n"));
}

static void t_numbers_count_up_within_the_year(ctest_t *test) {
    uint32_t first = 0;
    uint32_t second = 0;
    CHECK(test, ask_bench_reset());
    first = ask_bench_open("{\"title\":\"One\",\"place\":\"inside\"}");
    second = ask_bench_open("{\"title\":\"Two\",\"place\":\"inside\",\"night\":\"2026-12-01\",\"status\":\"investigating\","
                        "\"reason\":\"stated\",\"assignee\":2}");
    CHECK(test, first != 0u && second != 0u && first != second);
    CHECK_EQ_U64(test, cases_keep_find(ask_bench_book(), second)->number, 2026002);
    CHECK_EQ_U64(test, cases_keep_find(ask_bench_book(), second)->status, CASES_STATUS_INVESTIGATING);
    CHECK_EQ_U64(test, cases_keep_find(ask_bench_book(), second)->reason, CASES_REASON_STATED);
    CHECK_EQ_U64(test, cases_keep_find(ask_bench_book(), second)->assignee, ASK_BENCH_STAFF);
    CHECK_EQ_U64(test, cases_keep_find(ask_bench_book(), second)->night, 20788);
}

static void t_staff_may_not_open_a_case_and_the_refusal_is_audited(ctest_t *test) {
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OPEN, ASK_BENCH_STAFF, fight, "Refused: only owners can open a case; nothing was changed.\n"));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_CREATE, CASES_SEEN_REFUSED, 0, 0));
    CHECK_EQ_U64(test, cases_keep_count(ask_bench_book()), 0);
}

static void t_outsiders_are_refused_first_and_audited(ctest_t *test) {
    cases_viewed seen;
    call_request call = {.ticket = {.conn = ASK_BENCH_CONN, .person = ASK_BENCH_OWNER, .tool = CASES_TOOL_GET, .caller = CALL_CALLER_READER},
                         .starts = ASK_BENCH_STARTS, .address = {.system = ASK_BENCH_SYSTEM, .slot = ASK_BENCH_SLOT}, .args_bytes = 2};
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OPEN, ASK_BENCH_STRANGER, "not json", outsider_text));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_CREATE, CASES_SEEN_REFUSED, 0, 0));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_GET, ASK_BENCH_GONE, "{}", outsider_text));
    CHECK(test, ask_bench_seen_is(HOUSE_CASE_GET, CASES_SEEN_REFUSED, 0, 0));
    CHECK(test, ask_bench_send(&call, "{}", 2) == EVTEST_OK);
    CHECK_EQ_U64(test, ask_bench_outputs(), 2);
    CHECK(test, ask_bench_viewed(&seen) && seen.caller == CALL_CALLER_READER && seen.outcome == CASES_SEEN_REFUSED);
}

static void t_bad_arguments_are_refused_and_audited_as_invalid(ctest_t *test) {
    static const char *const asks[][2] = {
        {"{\"place\":\"inside\"}", "title is required\n"},
        {"{\"title\":\"\",\"place\":\"inside\"}", "title must be 1 to 160 bytes of text without control characters\n"},
        {"{\"title\":\"a\\nb\",\"place\":\"inside\"}", "title must be 1 to 160 bytes of text without control characters\n"},
        {"{\"title\":\"T\"}", "place is required: inside or outside\n"},
        {"{\"title\":\"T\",\"place\":\"roof\"}", "place must be inside or outside\n"},
        {"{\"title\":\"T\",\"place\":\"inside\",\"status\":\"lost\"}", "status must be open, investigating, decided or closed\n"},
        {"{\"title\":\"T\",\"place\":\"inside\",\"reason\":\"fun\"}", "reason must be legal evidence or stated\n"},
        {"{\"title\":\"T\",\"place\":\"inside\",\"night\":\"2099-01-01\"}", "night must be today or earlier\n"},
        {"{\"title\":\"T\",\"place\":\"inside\",\"night\":\"1999-12-31\"}",
         "night must be a day from 2000-01-01 to 2099-12-31 written YYYY-MM-DD\n"},
        {"{\"title\":\"T\",\"place\":\"inside\",\"assignee\":3}", "assignee 3 is not an active directory person\n"},
        {"{\"title\":\"T\",\"place\":\"inside\",\"colour\":1}", "unknown argument: colour.\n"},
    };
    CHECK(test, ask_bench_reset());
    for (uint32_t index = 0; index < sizeof asks / sizeof asks[0]; index++) {
        CHECK(test, ask_bench_refused_is(CASES_TOOL_OPEN, ASK_BENCH_OWNER, asks[index][0], asks[index][1]));
        CHECK(test, ask_bench_seen_is(HOUSE_CASE_CREATE, CASES_SEEN_INVALID, 0, 0));
    }
    CHECK_EQ_U64(test, cases_keep_count(ask_bench_book()), 0);
}

static void t_a_description_holds_16000_bytes(ctest_t *test) {
    static char ask[16200];
    size_t used = 0;
    CHECK(test, ask_bench_reset());
    static const char head[] = "{\"title\":\"Long\",\"place\":\"inside\",\"description\":\"";
    memcpy(ask, head, sizeof head - 1u);
    used = sizeof head - 1u;
    memset(ask + used, 'd', 16000);
    used += 16000;
    memcpy(ask + used, "\"}", 3);
    CHECK(test, ask_bench_open(ask) != 0u);
    ask[used] = 'd';
    memcpy(ask + used + 1, "\"}", 3);
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OPEN, ASK_BENCH_OWNER, ask,
                                 "description must be at most 16000 bytes of text; new line and tab are its only control characters\n"));
}

static void t_the_999th_number_of_a_year_is_the_last(ctest_t *test) {
    static cases_keep_state many;
    memset(&many, 0, sizeof many);
    many.book.count = 1;
    many.book.cases[0] = (cases_keep_case){.case_id = 5, .number = 2026999u, .opener = 1, .status = 1, .place = 1, .reason = 1};
    CHECK(test, ask_bench_reset());
    CHECK(test, ask_bench_preset(&many));
    CHECK(test, ask_bench_refused_is(CASES_TOOL_OPEN, ASK_BENCH_OWNER, fight,
                                 "Refused: the 999 case numbers of this year are used up; nothing was changed.\n"));
}

static void t_a_worker_is_refused(ctest_t *test) {
    static const uint8_t callers[3] = {CALL_CALLER_READER, CALL_CALLER_DESK, CALL_CALLER_INBOX};
    cases_viewed seen;
    bool is_error = false;
    call_request call = {.ticket = {.conn = ASK_BENCH_CONN, .person = ASK_BENCH_OWNER, .tool = CASES_TOOL_GET},
                         .starts = ASK_BENCH_STARTS, .address = {.system = ASK_BENCH_SYSTEM, .slot = ASK_BENCH_SLOT}, .args_bytes = 2};
    CHECK(test, ask_bench_reset());
    for (uint8_t index = 0; index < 3u; index++) {
        call.ticket.caller = callers[index];
        CHECK_EQ_I64(test, ask_bench_send(&call, "{}", 2), EVTEST_OK);
        CHECK_EQ_U64(test, ask_bench_outputs(), 2);
        CHECK_EQ_STR(test, ask_bench_reply(&is_error), outsider_text);
        CHECK(test, is_error);
        CHECK(test, ask_bench_viewed(&seen) && seen.caller == callers[index] && seen.outcome == CASES_SEEN_REFUSED);
    }
}

CTEST_SUITE("cases_ask_open", {"an_owner_opens_a_case_and_the_open_is_audited", t_an_owner_opens_a_case_and_the_open_is_audited},
            {"the_reply_names_the_case_and_says_it_is_kept", t_the_reply_names_the_case_and_says_it_is_kept},
            {"numbers_count_up_within_the_year", t_numbers_count_up_within_the_year},
            {"staff_may_not_open_a_case_and_the_refusal_is_audited", t_staff_may_not_open_a_case_and_the_refusal_is_audited},
            {"outsiders_are_refused_first_and_audited", t_outsiders_are_refused_first_and_audited},
            {"bad_arguments_are_refused_and_audited_as_invalid", t_bad_arguments_are_refused_and_audited_as_invalid},
            {"a_description_holds_16000_bytes", t_a_description_holds_16000_bytes},
            {"the_999th_number_of_a_year_is_the_last", t_the_999th_number_of_a_year_is_the_last},
            {"a_worker_is_refused", t_a_worker_is_refused})
