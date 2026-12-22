#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

enum { OUT_BYTES = 8192, SMALL_ROOM = 10, RUN_A = 5, RUN_B = 9, PAGE_A = 21, PAGE_B = 22 };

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

static const char PATCH_LINES[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\","
    "\"clear\":true,\"lines\":[\"+x sk-abcdefghijklmnopqrstuv\\\"\",\"-two\"]}}\n";
static const char LOG_AGAIN[] =
    "{\"version\":\"1.0\",\"juiAppendLog\":{\"surfaceId\":\"run\",\"componentId\":\"run_log\","
    "\"clear\":true,\"lines\":[\"one\",\"two\"]}}\n";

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

static void open_patch(uint64_t key, const char *text) {
    run_screen_patch *patch = &view.patch;
    memset(patch, 0, sizeof *patch);
    patch->key = key;
    patch->open = 1;
    patch->text_bytes = (uint32_t)strlen(text);
    memcpy(patch->text, text, patch->text_bytes);
    for (const char *place = text; *place != '\0'; place++) patch->rows += *place == '\n';
}

static run_screen_said append(run_screen_cursor *cursor, uint32_t room) {
    run_screen_out given = {.bytes = out_room, .cap = sizeof out_room, .room = room, .len = 0};
    run_screen_said said = run_screen_append(&view, cursor, &given);
    out_len = given.len;
    return said;
}

static void t_new_lines_go_once(ctest_t *test) {
    run_screen_cursor cursor = {.key = 0};
    hold_lines(RUN_A, "one\ntwo\n", 2u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    CHECK_EQ_MEM(test, out_room, out_len, TWO_LINES, sizeof TWO_LINES - 1u);
    CHECK_EQ_U64(test, cursor.key, RUN_A);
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
    run_screen_cursor cursor = {.key = RUN_A, .sent_end = 2u, .dirty = 1u};
    hold_lines(RUN_B, "", 0u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    CHECK_EQ_MEM(test, out_room, out_len, CLEARED, sizeof CLEARED - 1u);
    CHECK_EQ_U64(test, cursor.key, RUN_B);
    CHECK_EQ_U64(test, cursor.sent_end, 0u);
    CHECK_EQ_U64(test, cursor.dirty, 0u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_NONE);
    run_screen_forget(&cursor);
    CHECK_EQ_U64(test, cursor.key, 0u);
}

static void t_a_small_room_sends_fewer_lines(ctest_t *test) {
    run_screen_cursor cursor = {.key = 0};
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

static size_t put_letters(char *text, size_t from, char letter, size_t count) {
    memset(text + from, letter, count);
    return from + count;
}

static void t_a_long_line_goes_in_pieces(ctest_t *test) {
    static char text[OUT_BYTES];
    static char want[OUT_BYTES];
    run_screen_cursor cursor = {.key = 0};
    size_t len = put_letters(text, 0u, 'a', VIEWLOG_PIECE_MAX - 1u);
    memcpy(text + len, "\xd0\xb9", 2u);
    len = put_letters(text, len + 2u, 'b', VIEWLOG_PIECE_MAX);
    text[len] = '\n';
    hold_lines(RUN_A, text, 1u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    memcpy(want, ONE_LINE, sizeof ONE_LINE - sizeof "one\"]}}\n");
    len = put_letters(want, sizeof ONE_LINE - sizeof "one\"]}}\n", 'a', VIEWLOG_PIECE_MAX - 1u);
    memcpy(want + len, "\",\"\xd0\xb9", 5u);
    len = put_letters(want, len + 5u, 'b', VIEWLOG_PIECE_MAX - 2u);
    memcpy(want + len, "\",\"bb\"]}}\n", 10u);
    CHECK_EQ_MEM(test, out_room, out_len, want, strlen(want));
    CHECK_EQ_U64(test, cursor.sent_end, 1u);
}

static void t_a_key_goes_out_as_stars(ctest_t *test) {
    static const char key[] = "sk-abcdefghijklmnopqrstuvwxyz0123456789";
    static char text[OUT_BYTES];
    run_screen_cursor cursor = {.key = 0};
    size_t len = put_letters(text, 0u, 'a', VIEWLOG_PIECE_MAX - 10u);
    text[len] = ' ';
    memcpy(text + len + 1u, key, sizeof key - 1u);
    text[len + sizeof key] = '\n';
    hold_lines(RUN_A, text, 1u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    out_room[out_len] = '\0';
    CHECK(test, strstr(out_room, "sk-") == NULL);
    CHECK(test, strstr(out_room, "0123456789") == NULL);
    CHECK(test, strstr(out_room, "aaaa *********\",\"******************************\"]") != NULL);
    hold_lines(RUN_A, "MODEL_KEY=short and TOKEN=b\n", 1u);
    run_screen_forget(&cursor);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    out_room[out_len] = '\0';
    CHECK(test, strstr(out_room, "\"MODEL_KEY=***** and TOKEN=*\"") != NULL);
}

static void t_a_patch_takes_the_place_of_the_log(ctest_t *test) {
    run_screen_cursor cursor = {.key = 0};
    hold_lines(RUN_A, "one\ntwo\n", 2u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    open_patch(PAGE_A, "+x sk-abcdefghijklmnopqrstuv\"\n-two\n");
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    CHECK_EQ_MEM(test, out_room, out_len, PATCH_LINES, sizeof PATCH_LINES - 1u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_NONE);
    open_patch(PAGE_B, "+x sk-abcdefghijklmnopqrstuv\"\n-two\n");
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    CHECK_EQ_MEM(test, out_room, out_len, PATCH_LINES, sizeof PATCH_LINES - 1u);
    view.patch.open = 0;
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    CHECK_EQ_MEM(test, out_room, out_len, LOG_AGAIN, sizeof LOG_AGAIN - 1u);
}

static void t_a_lost_patch_only_clears(ctest_t *test) {
    run_screen_cursor cursor = {.key = RUN_A, .sent_end = 2u, .dirty = 1u};
    hold_lines(RUN_A, "one\ntwo\n", 2u);
    open_patch(PAGE_A, "");
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_UNIT);
    CHECK_EQ_MEM(test, out_room, out_len, CLEARED, sizeof CLEARED - 1u);
    CHECK_EQ_I64(test, append(&cursor, OUT_BYTES), RUN_SCREEN_SAID_NONE);
}

CTEST_SUITE("run_append",
            {"a_patch_takes_the_place_of_the_log", t_a_patch_takes_the_place_of_the_log},
            {"a_lost_patch_only_clears", t_a_lost_patch_only_clears},
            {"a_key_goes_out_as_stars", t_a_key_goes_out_as_stars},
            {"new_lines_go_once", t_new_lines_go_once},
            {"a_new_run_clears_a_used_log", t_a_new_run_clears_a_used_log},
            {"a_long_line_goes_in_pieces", t_a_long_line_goes_in_pieces},
            {"a_small_room_sends_fewer_lines", t_a_small_room_sends_fewer_lines})
