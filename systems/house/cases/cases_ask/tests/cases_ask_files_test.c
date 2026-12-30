#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/house/cases/cases_ask/tests/cases_ask_bench.h"

enum { ARGS_ROOM = 160, FIRST_FILE = 900 };

static const char fight[] = "{\"title\":\"Fight at the door\",\"place\":\"outside\"}";
static char args[ARGS_ROOM];

static void store(uint32_t case_id, uint32_t media, uint8_t type, uint64_t bytes) {
    static unsigned char payload[sizeof(cases_media_set) + CASES_HASH_BYTES];
    cases_media_set item = {.bytes = bytes, .media = media, .owner = case_id, .editor = ASK_BENCH_STAFF, .owner_kind = CASES_OWNER_CASE,
                            .scope = CASES_SCOPE_CASE, .type = type, .parts = 1};
    memcpy(payload, &item, sizeof item);
    memset(payload + sizeof item, 'h', CASES_HASH_BYTES);
    testfit_sure(ask_bench_fold(CASES_MEDIA_SET, payload, sizeof payload) == EVTEST_OK);
}

static const char *case_of(uint32_t case_id) {
    (void)snprintf(args, sizeof args, "{\"case\":%u}", (unsigned)case_id);
    return args;
}

static const char *erase_of(uint32_t case_id, bool sure) {
    (void)snprintf(args, sizeof args, sure ? "{\"case\":%u,\"reason\":\"old\",\"confirm\":\"erase case %u\"}" : "{\"case\":%u,\"reason\":\"old\"}",
                   (unsigned)case_id, (unsigned)case_id);
    return args;
}

static bool reply_has(const char *text) {
    const char *reply = ask_bench_reply(&(bool){true});
    return reply != NULL && strstr(reply, text) != NULL;
}

static void t_a_case_lists_its_own_files_newest_first(ctest_t *test) {
    uint32_t case_id = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    store(case_id, 70, UPLOAD_TYPE_JPEG, 3145729);
    store(case_id + 1u, 71, UPLOAD_TYPE_JPEG, 5);
    store(case_id, 72, UPLOAD_TYPE_QUICKTIME, 1024);
    CHECK_EQ_I64(test, ask_bench_ask_as(CASES_TOOL_GET, ASK_BENCH_OWNER, case_of(case_id)), EVTEST_OK);
    CHECK(test, reply_has("\nFiles:\n- file 72: video, 1 KB, added 2026-12-11 16:40 by staff-a\n"
                          "- file 70: picture, 3073 KB, added 2026-12-11 16:40 by staff-a\n"));
    CHECK(test, !reply_has("file 71"));
    CHECK_EQ_I64(test, ask_bench_ask_as(CASES_TOOL_GET, ASK_BENCH_STAFF, case_of(case_id)), EVTEST_OK);
    CHECK(test, !reply_has("file 7"));
}

static void t_past_twenty_files_the_older_ones_are_counted(ctest_t *test) {
    uint32_t case_id = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    for (uint32_t index = 0; index < 23u; index++) store(case_id, FIRST_FILE + index, UPLOAD_TYPE_PNG, 1024);
    CHECK_EQ_I64(test, ask_bench_ask_as(CASES_TOOL_GET, ASK_BENCH_OWNER, case_of(case_id)), EVTEST_OK);
    CHECK(test, reply_has("- file 922: "));
    CHECK(test, reply_has("- file 903: "));
    CHECK(test, !reply_has("- file 902: "));
    CHECK(test, reply_has("\n- and older files: 3\n"));
}

static void t_an_erase_says_how_many_files_go_with_the_case(ctest_t *test) {
    uint32_t case_id = 0;
    CHECK(test, ask_bench_reset());
    case_id = ask_bench_open(fight);
    store(case_id, 70, UPLOAD_TYPE_JPEG, 5);
    store(case_id, 71, UPLOAD_TYPE_JPEG, 5);
    CHECK_EQ_I64(test, ask_bench_ask_as(CASES_TOOL_ERASE, ASK_BENCH_OWNER, erase_of(case_id, false)), EVTEST_OK);
    CHECK(test, reply_has(" would end with it: none. Uploaded files that would go with it: 2. Tell the owner this"));
    CHECK_EQ_U64(test, ask_bench_count_of(CASES_ERASED), 0);
    CHECK_EQ_I64(test, ask_bench_ask_as(CASES_TOOL_ERASE, ASK_BENCH_OWNER, erase_of(case_id, true)), EVTEST_OK);
    CHECK(test, reply_has(". Uploaded files that went with it: 2. No tool shows it any more"));
    CHECK_EQ_U64(test, ask_bench_count_of(CASES_ERASED), 1);
}

CTEST_SUITE("cases_ask_files", {"a_case_lists_its_own_files_newest_first", t_a_case_lists_its_own_files_newest_first},
            {"past_twenty_files_the_older_ones_are_counted", t_past_twenty_files_the_older_ones_are_counted},
            {"an_erase_says_how_many_files_go_with_the_case", t_an_erase_says_how_many_files_go_with_the_case})
