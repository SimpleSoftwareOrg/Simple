#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

enum {
    LOOK_COMPS = 12,
    LOOK_PROPS = 24,
    LOOK_DATA = 8,
    LOOK_TEXT = 16384,
    OUT_BYTES = 8192,
    STATUS_BYTES = 32,
    SMALL_ROOM = 10,
    SHORT_STATE = 7,
    RUN_A = 5,
    RUN_B = 9,
    CODE = 3,
    NEGATIVE = -2
};

typedef struct look_arena {
    a2ui_view_comp_t comps[LOOK_COMPS];
    a2ui_view_prop_t props[LOOK_PROPS];
    a2ui_view_data_t data[LOOK_DATA];
    char text[LOOK_TEXT];
} look_arena;

static const char RUN_CREATE[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"run\","
    "\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n";
static const char RUN_COMPONENTS[] =
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"run\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"run_title\",\"run_status\",\"run_start\",\"run_stop\","
    "\"run_log\"]},"
    "{\"id\":\"run_title\",\"component\":\"Text\",\"text\":\"Run\"},"
    "{\"id\":\"run_status\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\","
    "\"args\":{\"value\":\"Status: ${/status}\"}}},"
    "{\"id\":\"run_start\",\"component\":\"Button\",\"child\":\"run_start_label\","
    "\"action\":{\"event\":{\"name\":\"start\"}},\"juiBusy\":{\"@path\":\"/starting\"},"
    "\"@checks\":[{\"condition\":{\"@call\":\"not\",\"args\":{\"value\":{\"@path\":\"/active\"}}},"
    "\"message\":\"Already running\"}]},"
    "{\"id\":\"run_start_label\",\"component\":\"Text\",\"text\":\"Start\"},"
    "{\"id\":\"run_stop\",\"component\":\"Button\",\"child\":\"run_stop_label\","
    "\"action\":{\"event\":{\"name\":\"stop\"}},\"juiBusy\":{\"@path\":\"/stopping\"},"
    "\"@checks\":[{\"condition\":{\"@path\":\"/active\"},\"message\":\"Not running\"}]},"
    "{\"id\":\"run_stop_label\",\"component\":\"Text\",\"text\":\"Stop\"},"
    "{\"id\":\"run_log\",\"component\":\"LogView\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.log.v1\","
    "\"label\":\"Output\",\"maxLines\":40,\"weight\":1}]}}\n";
static const char RUN_IDLE[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"value\":"
    "{\"active\":false,\"starting\":false,\"stopping\":false,\"status\":\"idle\"}}}\n";
static const char RUN_STOPPING[] =
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/active\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/stopping\",\"value\":true}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"run\",\"path\":\"/status\",\"value\":\"stopping\"}}\n";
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

static look_arena arenas[2];
static a2ui_view_surface_t before;
static a2ui_view_surface_t after;
static a2ui_view_scratch_t scratch;
static run_view view;
static char out_room[OUT_BYTES];
static char want_room[OUT_BYTES];
static uint32_t out_len;
static core_buf_t out;
static core_buf_t want;

static void init_surface(a2ui_view_surface_t *surface, look_arena *arena) {
    a2ui_view_caps_t caps = {LOOK_COMPS, LOOK_PROPS, LOOK_DATA, LOOK_TEXT};
    a2ui_view_mem_t mem = {arena->comps, arena->props, arena->data, arena->text};
    (void)a2ui_view_init(surface, &caps, &mem);
}

static a2ui_view_rc_t draw(a2ui_view_surface_t *surface, const run_view *state, uint32_t bytes, uint32_t index) {
    uiscreens_draw request = {.state = state, .bytes = bytes, .surface = index, .out = surface, .scratch = &scratch};
    a2ui_view_reset(surface);
    return run_screen_look.render(&request);
}

static void open_look(void) {
    init_surface(&before, &arenas[0]);
    init_surface(&after, &arenas[1]);
    memset(&view, 0, sizeof view);
    (void)core_buf_init(&out, out_room, sizeof out_room);
    (void)core_buf_init(&want, want_room, sizeof want_room);
}

static void expect_out(ctest_t *test) {
    core_str_t got = core_buf_str(&out);
    core_str_t wanted = core_buf_str(&want);
    CHECK(test, !core_buf_overflow(&out));
    CHECK_EQ_MEM(test, got.ptr, got.len, wanted.ptr, wanted.len);
}

static void t_the_idle_run_surface_is_pinned(ctest_t *test) {
    open_look();
    CHECK_EQ_I64(test, draw(&before, NULL, 0u, 0u), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_emit_full(&before, &scratch, &out), A2UI_VIEW_OK);
    core_buf_put_str(&want, core_str_from_cstr(RUN_CREATE));
    core_buf_put_str(&want, core_str_from_cstr(RUN_COMPONENTS));
    core_buf_put_str(&want, core_str_from_cstr(RUN_IDLE));
    expect_out(test);
    CHECK_EQ_I64(test, draw(&after, &view, sizeof view, 0u), A2UI_VIEW_OK);
    (void)core_buf_init(&out, out_room, sizeof out_room);
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&before, &after, &scratch, &out), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, core_buf_len(&out), 0u);
    CHECK_EQ_I64(test, draw(&after, &view, sizeof view, 1u), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, after.surface_id.len, 0u);
    CHECK_EQ_I64(test, draw(&after, &view, SHORT_STATE, 0u), A2UI_VIEW_BAD_ARG);
}

static void t_a_stop_press_changes_three_paths(ctest_t *test) {
    open_look();
    CHECK_EQ_I64(test, draw(&before, NULL, 0u, 0u), A2UI_VIEW_OK);
    view.run_id = RUN_A;
    view.phase = RUN_SCREEN_RUNNING;
    view.stopping = 1;
    CHECK_EQ_I64(test, draw(&after, &view, sizeof view, 0u), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&before, &after, &scratch, &out), A2UI_VIEW_OK);
    core_buf_put_str(&want, core_str_from_cstr(RUN_STOPPING));
    expect_out(test);
}

static bool status_is(uint8_t phase, uint8_t ending, const char *expected) {
    char text[STATUS_BYTES];
    size_t len;
    view.phase = phase;
    view.ending = ending;
    len = run_screen_status(&view, text, sizeof text);
    return len == strlen(expected) && memcmp(text, expected, len) == 0;
}

static void t_the_status_words(ctest_t *test) {
    char text[STATUS_BYTES];
    memset(&view, 0, sizeof view);
    CHECK_EQ_U64(test, run_screen_status(NULL, text, sizeof text), 6u);
    CHECK(test, status_is(RUN_SCREEN_IDLE, 0u, "\"idle\""));
    CHECK(test, status_is(RUN_SCREEN_STARTING, 0u, "\"starting\""));
    CHECK(test, status_is(RUN_SCREEN_RUNNING, 0u, "\"running\""));
    view.stopping = 1;
    CHECK(test, status_is(RUN_SCREEN_RUNNING, 0u, "\"stopping\""));
}

static void t_the_end_words(ctest_t *test) {
    char text[STATUS_BYTES];
    memset(&view, 0, sizeof view);
    view.code = CODE;
    CHECK(test, status_is(RUN_SCREEN_ENDED, RUN_SCREEN_END_EXITED, "\"exit code 3\""));
    view.code = NEGATIVE;
    CHECK(test, status_is(RUN_SCREEN_ENDED, RUN_SCREEN_END_EXITED, "\"exit code -2\""));
    CHECK(test, status_is(RUN_SCREEN_ENDED, RUN_SCREEN_END_KILLED, "\"killed\""));
    CHECK(test, status_is(RUN_SCREEN_ENDED, RUN_SCREEN_END_TIMED_OUT, "\"timed out\""));
    CHECK(test, status_is(RUN_SCREEN_ENDED, RUN_SCREEN_END_UNKNOWN, "\"unknown\""));
    CHECK(test, status_is(RUN_SCREEN_ENDED, RUN_SCREEN_END_REFUSED, "\"refused\""));
    CHECK_EQ_U64(test, run_screen_status(&view, text, 4u), 0u);
}

static void hold_lines(uint64_t run_id, const char *text, uint32_t lines) {
    memset(&view, 0, sizeof view);
    view.run_id = run_id;
    view.phase = RUN_SCREEN_RUNNING;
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

CTEST_SUITE("run_look",
            {"the_idle_run_surface_is_pinned", t_the_idle_run_surface_is_pinned},
            {"a_stop_press_changes_three_paths", t_a_stop_press_changes_three_paths},
            {"the_status_words", t_the_status_words},
            {"the_end_words", t_the_end_words},
            {"new_lines_go_once", t_new_lines_go_once},
            {"a_new_run_clears_a_used_log", t_a_new_run_clears_a_used_log},
            {"a_small_room_sends_fewer_lines", t_a_small_room_sends_fewer_lines})
