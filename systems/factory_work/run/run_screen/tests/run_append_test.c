#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

enum { OUT_BYTES = 8192, SMALL_ROOM = 10, RUN_A = 5, RUN_B = 9 };

static const char TWO_LINES[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\","
    "\"lines\":[\"one\",\"two\"]}}\n";
static const char CLEARED[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\","
    "\"clear\":true,\"lines\":[]}}\n";
static const char ONE_LINE[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\","
    "\"lines\":[\"one\"]}}\n";
static const char TWO_MORE[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\","
    "\"lines\":[\"two\",\"six\"]}}\n";
static const char ESCAPED[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\","
    "\"lines\":[\"a\\\"b\\u0009c\"]}}\n";

static run_view view;
static char out_room[OUT_BYTES];
static uint32_t out_len;

static void hold_lines(uint64_t run_id, const char *text, uint32_t lines) {
    memset(&view, 0, sizeof view);
    view.run_id = run_id;
    view.log_count = lines;
    view.text_bytes = (uint32_t)strlen(text);
    memcpy(view.text, text, view.text_bytes);
}

static run_screen_said append(run_screen_cursor *cursor, uint32_t room) {
    run_screen_out given = {.bytes = out_room, .cap = sizeof out_room, .room = room, .len = 0};
    run_screen_said said = run_screen_append(&view, cursor, &given);
    out_len = given.len;
    return said;
}

static void t_new_lines_go_once(ctest_t *test) {
    run_screen_cursor cursor = {.run_id = 0};
    hold_lines(RUN_A, "one\ntwo\n", 2u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    CHECK_EQ_MEM(test, out_room, out_len, TWO_LINES, sizeof TWO_LINES - 1u);
    CHECK_EQ_U64(test, cursor.run_id, RUN_A);
    CHECK_EQ_U64(test, cursor.sent_end, 2u);
    CHECK_EQ_U64(test, cursor.dirty, 1u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_NONE);
    CHECK_EQ_U64(test, out_len, 0u);
    hold_lines(RUN_A, "a\"b\tc\n", 1u);
    run_screen_forget(&cursor);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    CHECK_EQ_MEM(test, out_room, out_len, ESCAPED, sizeof ESCAPED - 1u);
}

static void t_a_new_run_clears_a_used_log(ctest_t *test) {
    run_screen_cursor cursor = {.run_id = RUN_A, .sent_end = 2u, .dirty = 1u};
    hold_lines(RUN_B, "", 0u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    CHECK_EQ_MEM(test, out_room, out_len, CLEARED, sizeof CLEARED - 1u);
    CHECK_EQ_U64(test, cursor.run_id, RUN_B);
    CHECK_EQ_U64(test, cursor.sent_end, 0u);
    CHECK_EQ_U64(test, cursor.dirty, 0u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_NONE);
    run_screen_forget(&cursor);
    CHECK_EQ_U64(test, cursor.run_id, 0u);
}

static void t_a_small_room_sends_fewer_lines(ctest_t *test) {
    run_screen_cursor cursor = {.run_id = 0};
    hold_lines(RUN_A, "one\ntwo\nsix\n", 3u);
    CHECK_EQ_I64(test, append(&cursor, SMALL_ROOM), RUN_SCREEN_SAID_ROOM);
    CHECK_EQ_U64(test, cursor.sent_end, 0u);
    CHECK_EQ_I64(test, append(&cursor, sizeof ONE_LINE), RUN_SCREEN_SAID_UNIT);
    CHECK_EQ_MEM(test, out_room, out_len, ONE_LINE, sizeof ONE_LINE - 1u);
    CHECK_EQ_U64(test, cursor.sent_end, 1u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    CHECK_EQ_MEM(test, out_room, out_len, TWO_MORE, sizeof TWO_MORE - 1u);
    CHECK_EQ_U64(test, cursor.sent_end, 3u);
}

CTEST_SUITE("run_append",
            {"new_lines_go_once", t_new_lines_go_once},
            {"a_new_run_clears_a_used_log", t_a_new_run_clears_a_used_log},
            {"a_small_room_sends_fewer_lines", t_a_small_room_sends_fewer_lines})
