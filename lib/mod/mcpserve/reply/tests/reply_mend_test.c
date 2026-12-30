#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/reply/tests/reply_bench.h"

static const char add_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                               "\"arguments\":{\"action\":\"add\",\"amount\":3}}}";

static const char ping_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"ping\"}}}";

typedef struct mend_case {
    const char *stored;
    const char *shown;
    uint32_t replaced;
    uint8_t is_error;
    uint8_t reserved[3];
} mend_case;

static const mend_case broken[] = {
    {"Sold \xD0\xA1\xD0: 3", "Sold \xD0\xA1?: 3", 1, 0, {0}},
    {"cut at the end \xD0", "cut at the end ?", 1, 0, {0}},
    {"\xE2\x82 euro, \xF0\x9F\x8D drink", "?? euro, ??? drink", 5, 0, {0}},
    {"\x80 \xC0\xAF \xED\xA0\x80 \xFF", "? ?? ??? ?", 7, 0, {0}},
    {"Refused: \xD0", "Refused: ?", 1, 1, {0}},
};

static void check_note(ctest_t *test, uint64_t conn, uint32_t replaced) {
    mcpserve_answer_mended note;
    bench_record record;
    memset(&note, 0, sizeof note);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_MENDED), 1);
    if (reply_bench_nth(BENCH_MENDED, 0, &record)) memcpy(&note, record.payload, sizeof note);
    CHECK_EQ_U64(test, note.conn, conn);
    CHECK_EQ_U64(test, note.replaced, replaced);
    CHECK_EQ_U64(test, note.family, BENCH_FAMILY_KIOSK);
    CHECK_EQ_U64(test, note.action, BENCH_ACTION_PING);
}

static void check_mended(ctest_t *test, uint64_t conn, const mend_case *entry) {
    bench_pending spec = reply_bench_sent(conn);
    menu_oracle_mode shown = {MENU_ORACLE_ADMIT, entry->is_error, {0}, entry->shown};
    mcp_in_t request = reply_bench_request(&spec, core_str_from_cstr(ping_body));
    spec.family = BENCH_FAMILY_KIOSK;
    spec.action = BENCH_ACTION_PING;
    spec.tool = MENU_KIOSK_PING;
    CHECK_EQ_I64(test, reply_bench_open_call(&spec), EVTEST_OK);
    CHECK_EQ_I64(test, reply_bench_reply(conn, entry->stored, entry->is_error), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_count(BENCH_SEND), 1);
    CHECK(test, reply_bench_same_answer(conn, &request, &shown));
    check_note(test, conn, entry->replaced);
    CHECK(test, reply_bench_call_of(conn) == NULL);
}

static void t_each_byte_that_is_no_utf8_is_answered_as_a_question_mark(ctest_t *test) {
    CHECK(test, reply_bench_open());
    for (uint32_t index = 0; index < sizeof broken / sizeof broken[0]; index++) check_mended(test, 100u + index, &broken[index]);
}

static void t_sound_text_is_answered_as_it_is_and_leaves_no_note(ctest_t *test) {
    static const char sound[] = "\xD0\xA1\xD0\xBE\xD1\x84\xD0\xB8\xD1\x8F, 5 \xE2\x82\xAC, \xF0\x9F\x8D\xB9?";
    bench_pending spec = reply_bench_sent(200);
    const menu_oracle_mode shown = {MENU_ORACLE_ADMIT, 0, {0}, sound};
    mcp_in_t request = reply_bench_request(&spec, core_str_from_cstr(add_body));
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_open_call(&spec), EVTEST_OK);
    CHECK_EQ_I64(test, reply_bench_reply(200, sound, 0), EVTEST_OK);
    CHECK(test, reply_bench_same_answer(200, &request, &shown));
    CHECK_EQ_U64(test, reply_bench_count(BENCH_MENDED), 0);
}

static void t_a_reply_no_call_waits_for_leaves_no_note(ctest_t *test) {
    CHECK(test, reply_bench_open());
    CHECK_EQ_I64(test, reply_bench_reply(300, "cut \xD0", 0), EVTEST_OK);
    CHECK_EQ_U64(test, reply_bench_outputs(), 0);
}

CTEST_SUITE("reply_mend",
            {"each_byte_that_is_no_utf8_is_answered_as_a_question_mark",
             t_each_byte_that_is_no_utf8_is_answered_as_a_question_mark},
            {"sound_text_is_answered_as_it_is_and_leaves_no_note", t_sound_text_is_answered_as_it_is_and_leaves_no_note},
            {"a_reply_no_call_waits_for_leaves_no_note", t_a_reply_no_call_waits_for_leaves_no_note})
