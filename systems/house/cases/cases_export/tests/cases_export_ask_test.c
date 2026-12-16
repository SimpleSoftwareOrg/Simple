#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/cases/cases_export/tests/cases_export_bench.h"

static void check_seen(ctest_t *test, uint32_t person, uint32_t case_id, uint8_t outcome) {
    cases_viewed seen = {0};
    CHECK(test, export_output(CASES_VIEWED, &seen, sizeof seen));
    CHECK_EQ_U64(test, export_count(CASES_VIEWED), 1);
    CHECK_EQ_U64(test, seen.action, HOUSE_CASE_EXPORT);
    CHECK_EQ_U64(test, seen.person, person);
    CHECK_EQ_U64(test, seen.case_id, case_id);
    CHECK_EQ_U64(test, seen.outcome, outcome);
}

static void check_refused(ctest_t *test, const char *text) {
    CHECK_EQ_STR(test, export_reply(), text);
    CHECK_EQ_U64(test, export_count(CASES_EXPORT_WRITE), 0);
    CHECK_EQ_U64(test, export_count(CASES_EXPORT_DROP), 0);
}

static const char made_text[] =
    "The export of case 2026-501 is being made; it takes a few seconds. An owner downloads it on the /media page under Case export, with "
    "the case number 500. Available until 2026-12-12 12:00 UTC+02:00; a restart of the server removes it earlier. After that, make it "
    "again.\nBefore it is given to anybody, check the entries for real names: the file copies what people typed. Contacts are left out "
    "and staff appear as a number.\n";

static void t_an_owner_asks_and_hears_until_when_it_is_there(ctest_t *test) {
    export_write write = {0};
    CHECK(test, export_reset());
    export_ask(EXPORT_CASE, EXPORT_OWNER);
    CHECK_EQ_STR(test, export_reply(), made_text);
    CHECK(test, export_output(CASES_EXPORT_WRITE, &write, sizeof write));
    CHECK_EQ_U64(test, write.case_id, EXPORT_CASE);
    CHECK_EQ_U64(test, write.editor, EXPORT_OWNER);
    CHECK_EQ_U64(test, write.starts, EXPORT_STARTS);
    check_seen(test, EXPORT_OWNER, EXPORT_CASE, CASES_SEEN_ALLOWED);
}

static void t_nobody_but_an_owner_can_ask(ctest_t *test) {
    static const char text[] = "Refused: only owners can export a case, signed in as a person; nothing was made.\n";
    call_request service = {.ticket = {.conn = EXPORT_CONN, .person = EXPORT_OWNER, .tool = CASES_TOOL_EXPORT, .caller = CALL_CALLER_READER},
                            .starts = EXPORT_STARTS, .address = {.system = 6, .slot = 2}};
    CHECK(test, export_reset());
    export_ask(EXPORT_CASE, EXPORT_STAFF);
    check_refused(test, text);
    check_seen(test, EXPORT_STAFF, EXPORT_CASE, CASES_SEEN_REFUSED);
    export_ask(EXPORT_CASE, 9);
    check_refused(test, text);
    check_seen(test, 9, 0, CASES_SEEN_REFUSED);
    export_call(&service, "{\"case\":500}");
    check_refused(test, text);
    export_ask(999, EXPORT_OWNER);
    check_refused(test, "Not found: there is no such case that you may see.\n");
    check_seen(test, EXPORT_OWNER, 999, CASES_SEEN_NOT_FOUND);
}

static void t_wrong_arguments_make_nothing(ctest_t *test) {
    call_request call = {.ticket = {.conn = EXPORT_CONN, .person = EXPORT_OWNER, .tool = CASES_TOOL_EXPORT, .caller = CALL_CALLER_PERSON},
                         .starts = EXPORT_STARTS, .address = {.system = 6, .slot = 2}};
    CHECK(test, export_reset());
    export_call(&call, "{\"case\":500,\"names\":true}");
    check_refused(test, "unknown argument: names.\n");
    export_call(&call, "{}");
    CHECK_EQ_U64(test, export_count(CASES_EXPORT_WRITE), 0);
    check_seen(test, EXPORT_OWNER, 0, CASES_SEEN_INVALID);
    export_call(&call, "no json");
    CHECK_EQ_U64(test, export_count(CASES_EXPORT_WRITE), 0);
    call.ticket.tool = CASES_TOOL_ERASE;
    export_call(&call, "{\"case\":500}");
    CHECK_EQ_U64(test, export_count(CASES_CALL_REPLY), 0);
}

static void t_asking_again_waits_or_replaces(ctest_t *test) {
    export_drop drop = {0};
    uint64_t stream = 0;
    CHECK(test, export_reset());
    export_ask(EXPORT_CASE, EXPORT_OWNER);
    stream = export_stream();
    export_ask(EXPORT_CASE, EXPORT_SECOND);
    check_refused(test, "This export is already being made; look on the /media page in a few seconds.\n");
    export_written_as(stream, EXPORT_OK);
    CHECK_EQ_U64(test, export_count(CASES_EXPORTED), 1);
    export_ask(EXPORT_CASE, EXPORT_SECOND);
    CHECK(test, export_output(CASES_EXPORT_DROP, &drop, sizeof drop));
    CHECK_EQ_I64(test, memcmp(drop.hash, &stream, sizeof stream), 0);
    CHECK(test, export_stream() != stream);
    CHECK_EQ_U64(test, cases_export_of_case(export_book(), EXPORT_CASE)->editor, EXPORT_SECOND);
}

static void t_a_failed_try_is_told_at_the_next_one(ctest_t *test) {
    CHECK(test, export_reset());
    export_ask(EXPORT_CASE, EXPORT_OWNER);
    export_written_as(export_stream(), EXPORT_TOO_BIG);
    CHECK_EQ_U64(test, export_count(CASES_EXPORTED) + export_count(CASES_EXPORT_DROP), 0);
    export_ask(EXPORT_CASE, EXPORT_OWNER);
    CHECK(test, strstr(export_reply(), "\nThe last try failed: the text is over 1 MiB, the most an export can hold.\n") != NULL);
    CHECK_EQ_U64(test, export_count(CASES_EXPORT_WRITE), 1);
}

static void t_eight_at_once_and_sixteen_kept(ctest_t *test) {
    uint64_t streams[CASES_EXPORT_OPEN] = {0};
    CHECK(test, export_reset());
    for (uint32_t index = 1; index <= 17; index++) export_case_open(index);
    for (uint32_t index = 0; index < CASES_EXPORT_OPEN; index++) {
        export_ask(index + 1u, EXPORT_OWNER);
        streams[index] = export_stream();
    }
    export_ask(9, EXPORT_OWNER);
    check_refused(test, "Refused: 8 exports are being made, the most at once; try again in a minute; nothing was made.\n");
    for (uint32_t index = 0; index < CASES_EXPORT_OPEN; index++) export_written_as(streams[index], EXPORT_OK);
    for (uint32_t case_id = 9; case_id <= 16; case_id++) export_ready(case_id, EXPORT_OWNER);
    export_ask(17, EXPORT_OWNER);
    check_refused(test, "Refused: 16 exports are kept, the most; they go at noon and at midnight, each within 24 hours; nothing was made.\n");
    export_ask(16, EXPORT_OWNER);
    CHECK_EQ_U64(test, export_count(CASES_EXPORT_WRITE), 1);
    CHECK_EQ_U64(test, export_book()->dropped, 0);
}

CTEST_SUITE("cases_export_ask", {"an_owner_asks_and_hears_until_when_it_is_there", t_an_owner_asks_and_hears_until_when_it_is_there},
            {"nobody_but_an_owner_can_ask", t_nobody_but_an_owner_can_ask}, {"wrong_arguments_make_nothing", t_wrong_arguments_make_nothing},
            {"asking_again_waits_or_replaces", t_asking_again_waits_or_replaces},
            {"a_failed_try_is_told_at_the_next_one", t_a_failed_try_is_told_at_the_next_one},
            {"eight_at_once_and_sixteen_kept", t_eight_at_once_and_sixteen_kept})
