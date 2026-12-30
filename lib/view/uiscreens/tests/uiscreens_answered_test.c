#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/uiscreens/tests/uilook.h"

enum { ANSWERED_OLD_PRESSES = 100 };

static const uint64_t ANSWERED_SESSION = UINT64_C(0x0123456789abcdef);

typedef struct pressed_state {
    uilook_state look;
    a2ui_press_t press[UISCREENS_SLOTS];
    bool named[UISCREENS_SLOTS];
} pressed_state;

static uilook_room room;
static uiscreens screens;
static pressed_state state;
static uilook_state plain_state;
static char unit[UISCREENS_UNIT_ROOM];
static char want_room[UISCREENS_UNIT_ROOM];
static core_buf_t want;

static a2ui_view_rc_t pressed_render(const uiscreens_draw *draw) {
    const pressed_state *held = draw->state;
    return held == NULL ? A2UI_VIEW_BAD_ARG : uilook_draw(&held->look, draw);
}

static bool pressed_answered(const void *raw, uint32_t slot, a2ui_press_t *press) {
    const pressed_state *held = raw;
    *press = held->press[slot];
    return held->named[slot];
}

static const uiscreens_look pressed_look = {.render = pressed_render, .answered = pressed_answered};

static bool start(uint32_t surfaces) {
    memset(&state, 0, sizeof state);
    (void)core_buf_init(&want, want_room, sizeof want_room);
    return uilook_init(&room, &screens, &pressed_look, surfaces);
}

static void redraw(int64_t count) {
    state.look.count = count;
    uiscreens_refresh(&screens, &state, sizeof state);
}

static void press_in(uint32_t slot, uint32_t input) {
    state.named[slot] = true;
    state.press[slot] = (a2ui_press_t){ANSWERED_SESSION, input};
}

static void want_answered(ctest_t *test, uint32_t input) {
    const a2ui_press_t press = {ANSWERED_SESSION, input};
    CHECK_EQ_I64(test, a2ui_encode_answered(&want, &press), A2UI_OUT_OK);
}

static uiscreens_rc next_in(uint32_t slot, uint32_t room_bytes, uiscreens_out *out) {
    *out = (uiscreens_out){.bytes = unit, .cap = sizeof unit, .room = room_bytes};
    return uiscreens_next(&screens, slot, out);
}

static void expect_want(ctest_t *test, uint32_t slot) {
    uiscreens_out out;
    core_str_t bytes = core_buf_str(&want);
    CHECK_EQ_I64(test, next_in(slot, UISCREENS_UNIT_MAX, &out), UISCREENS_UNIT);
    CHECK_EQ_MEM(test, out.bytes, out.len, bytes.ptr, bytes.len);
    (void)core_buf_init(&want, want_room, sizeof want_room);
}

static void expect_none(ctest_t *test, uint32_t slot) {
    uiscreens_out out;
    CHECK_EQ_I64(test, next_in(slot, UISCREENS_UNIT_MAX, &out), UISCREENS_NONE);
    CHECK_EQ_U64(test, out.len, 0u);
}

static bool unit_has(uint32_t slot, const char *text) {
    uiscreens_out out;
    if (next_in(slot, UISCREENS_UNIT_MAX, &out) != UISCREENS_UNIT) return false;
    return core_str_find((core_str_t){out.bytes, out.len}, core_str_from_cstr(text)) != CORE_NPOS;
}

static void start_held(ctest_t *test) {
    CHECK(test, start(1u));
    redraw(0);
    uilook_full(&want, 0u);
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static uint32_t answer_len(ctest_t *test, uint32_t input) {
    want_answered(test, input);
    uint32_t len = core_buf_len(&want) & UINT32_MAX;
    (void)core_buf_init(&want, want_room, sizeof want_room);
    return len;
}

static void test_the_line_is_exactly_this(ctest_t *test) {
    static const char line[] = "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"0123456789abcdef-7\"}}\n";
    start_held(test);
    press_in(0u, 7u);
    redraw(0);
    core_buf_put_str(&want, core_str_from_cstr(line));
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static void test_the_answer_comes_after_its_screens(ctest_t *test) {
    start_held(test);
    press_in(0u, 1u);
    redraw(1);
    uilook_diff(&want, 1u);
    expect_want(test, 0u);
    want_answered(test, 1u);
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static void test_it_comes_after_every_screen(ctest_t *test) {
    CHECK(test, start(2u));
    state.look.second = 1u;
    redraw(0);
    uilook_full(&want, 0u);
    expect_want(test, 0u);
    CHECK(test, unit_has(0u, "\"surfaceId\":\"second\""));
    expect_none(test, 0u);
    press_in(0u, 1u);
    state.look.second = 0u;
    redraw(1);
    uilook_diff(&want, 1u);
    expect_want(test, 0u);
    uilook_delete(&want, "second");
    expect_want(test, 0u);
    want_answered(test, 1u);
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static void test_a_press_that_changed_nothing_is_answered_too(ctest_t *test) {
    start_held(test);
    press_in(0u, 1u);
    redraw(0);
    want_answered(test, 1u);
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static void test_a_first_picture_comes_before_the_answer(ctest_t *test) {
    CHECK(test, start(1u));
    press_in(0u, 1u);
    redraw(0);
    uilook_full(&want, 0u);
    expect_want(test, 0u);
    want_answered(test, 1u);
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static void test_each_press_is_answered_once(ctest_t *test) {
    start_held(test);
    press_in(0u, 1u);
    redraw(0);
    want_answered(test, 1u);
    expect_want(test, 0u);
    expect_none(test, 0u);
    redraw(0);
    expect_none(test, 0u);
    redraw(0);
    expect_none(test, 0u);
    press_in(0u, 2u);
    redraw(0);
    want_answered(test, 2u);
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static void test_only_the_newest_of_several(ctest_t *test) {
    start_held(test);
    press_in(0u, 5u);
    redraw(1);
    press_in(0u, 6u);
    redraw(2);
    press_in(0u, 7u);
    redraw(3);
    uilook_delete(&want, "skeleton");
    uilook_full(&want, 3u);
    expect_want(test, 0u);
    want_answered(test, 7u);
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static void test_an_old_window_never_gets_the_line(ctest_t *test) {
    start_held(test);
    for (uint32_t step = 1u; step <= ANSWERED_OLD_PRESSES; step++) {
        state.press[0] = (a2ui_press_t){ANSWERED_SESSION, step};
        state.named[0] = false;
        redraw(step);
        uilook_diff(&want, step);
        expect_want(test, 0u);
        expect_none(test, 0u);
    }
}

static void test_a_window_without_the_call_gets_the_bytes_of_today(ctest_t *test) {
    memset(&plain_state, 0, sizeof plain_state);
    (void)core_buf_init(&want, want_room, sizeof want_room);
    CHECK(test, uilook_init(&room, &screens, &uilook_look, 1u));
    uiscreens_refresh(&screens, &plain_state, sizeof plain_state);
    uilook_full(&want, 0u);
    expect_want(test, 0u);
    expect_none(test, 0u);
    for (uint32_t step = 1u; step <= ANSWERED_OLD_PRESSES; step++) {
        plain_state.count = step;
        uiscreens_refresh(&screens, &plain_state, sizeof plain_state);
        uilook_diff(&want, step);
        expect_want(test, 0u);
        expect_none(test, 0u);
    }
}

static void test_a_new_session_does_not_get_the_old_press(ctest_t *test) {
    start_held(test);
    press_in(0u, 1u);
    redraw(0);
    uiscreens_reset(&screens, 0u);
    uilook_full(&want, 0u);
    expect_want(test, 0u);
    expect_none(test, 0u);
    redraw(0);
    expect_none(test, 0u);
    press_in(0u, 2u);
    redraw(0);
    want_answered(test, 2u);
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static void test_a_closed_connection_leaves_nothing(ctest_t *test) {
    start_held(test);
    press_in(0u, 1u);
    redraw(0);
    state.named[0] = false;
    redraw(0);
    uilook_delete(&want, "skeleton");
    uilook_full(&want, 0u);
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static void test_each_connection_gets_its_own_press(ctest_t *test) {
    start_held(test);
    uilook_full(&want, 0u);
    expect_want(test, 1u);
    expect_none(test, 1u);
    press_in(0u, 3u);
    press_in(1u, 4u);
    redraw(0);
    want_answered(test, 3u);
    expect_want(test, 0u);
    expect_none(test, 0u);
    want_answered(test, 4u);
    expect_want(test, 1u);
    expect_none(test, 1u);
    uilook_full(&want, 0u);
    expect_want(test, 2u);
    expect_none(test, 2u);
}

static void test_too_little_room_and_the_line_waits(ctest_t *test) {
    uiscreens_out out;
    uint32_t len;
    start_held(test);
    press_in(0u, 1u);
    redraw(0);
    len = answer_len(test, 1u);
    CHECK_EQ_I64(test, next_in(0u, len - 1u, &out), UISCREENS_ROOM);
    CHECK_EQ_U64(test, out.len, 0u);
    CHECK_EQ_I64(test, next_in(0u, len - 1u, &out), UISCREENS_ROOM);
    CHECK_EQ_U64(test, out.len, 0u);
    want_answered(test, 1u);
    CHECK_EQ_I64(test, next_in(0u, len, &out), UISCREENS_UNIT);
    CHECK_EQ_MEM(test, out.bytes, out.len, want_room, len);
    (void)core_buf_init(&want, want_room, sizeof want_room);
    expect_none(test, 0u);
}

static void test_a_waiting_line_lets_new_screens_first(ctest_t *test) {
    uiscreens_out out;
    start_held(test);
    press_in(0u, 1u);
    redraw(0);
    CHECK_EQ_I64(test, next_in(0u, 10u, &out), UISCREENS_ROOM);
    CHECK_EQ_U64(test, out.len, 0u);
    redraw(1);
    uilook_diff(&want, 1u);
    expect_want(test, 0u);
    want_answered(test, 1u);
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static void test_too_small_a_buffer_is_too_little_room(ctest_t *test) {
    uiscreens_out out;
    uint32_t len;
    start_held(test);
    press_in(0u, 1u);
    redraw(0);
    len = answer_len(test, 1u);
    out = (uiscreens_out){.bytes = unit, .cap = len, .room = UISCREENS_UNIT_MAX};
    CHECK_EQ_I64(test, uiscreens_next(&screens, 0u, &out), UISCREENS_ROOM);
    CHECK_EQ_U64(test, out.len, 0u);
    want_answered(test, 1u);
    out = (uiscreens_out){.bytes = unit, .cap = len + 1u, .room = UISCREENS_UNIT_MAX};
    CHECK_EQ_I64(test, uiscreens_next(&screens, 0u, &out), UISCREENS_UNIT);
    CHECK_EQ_MEM(test, out.bytes, out.len, want_room, len);
    (void)core_buf_init(&want, want_room, sizeof want_room);
    expect_none(test, 0u);
}

static void test_a_broken_screen_does_not_hold_the_answer(ctest_t *test) {
    CHECK(test, start(1u));
    state.look.broken = 1u;
    press_in(0u, 1u);
    redraw(0);
    want_answered(test, 1u);
    expect_want(test, 0u);
    expect_none(test, 0u);
    CHECK_EQ_U64(test, uiscreens_skipped(&screens, 0u), 1u);
}

static void test_session_0_number_0_is_a_press(ctest_t *test) {
    static const char line[] = "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"0000000000000000-0\"}}\n";
    start_held(test);
    state.named[0] = true;
    state.press[0] = (a2ui_press_t){0u, 0u};
    redraw(0);
    core_buf_put_str(&want, core_str_from_cstr(line));
    expect_want(test, 0u);
    expect_none(test, 0u);
}

static void test_no_state_asks_nobody(ctest_t *test) {
    start_held(test);
    press_in(0u, 1u);
    uiscreens_refresh(&screens, NULL, 0u);
    expect_none(test, 0u);
    CHECK_EQ_U64(test, uiscreens_skipped(&screens, 0u), 1u);
}

CTEST_SUITE("uiscreens_answered",
            {"the_line_is_exactly_this", test_the_line_is_exactly_this},
            {"the_answer_comes_after_its_screens", test_the_answer_comes_after_its_screens},
            {"it_comes_after_every_screen", test_it_comes_after_every_screen},
            {"a_press_that_changed_nothing_is_answered_too", test_a_press_that_changed_nothing_is_answered_too},
            {"a_first_picture_comes_before_the_answer", test_a_first_picture_comes_before_the_answer},
            {"each_press_is_answered_once", test_each_press_is_answered_once},
            {"only_the_newest_of_several", test_only_the_newest_of_several},
            {"an_old_window_never_gets_the_line", test_an_old_window_never_gets_the_line},
            {"a_window_without_the_call_gets_the_bytes_of_today", test_a_window_without_the_call_gets_the_bytes_of_today},
            {"a_new_session_does_not_get_the_old_press", test_a_new_session_does_not_get_the_old_press},
            {"a_closed_connection_leaves_nothing", test_a_closed_connection_leaves_nothing},
            {"each_connection_gets_its_own_press", test_each_connection_gets_its_own_press},
            {"too_little_room_and_the_line_waits", test_too_little_room_and_the_line_waits},
            {"a_waiting_line_lets_new_screens_first", test_a_waiting_line_lets_new_screens_first},
            {"too_small_a_buffer_is_too_little_room", test_too_small_a_buffer_is_too_little_room},
            {"a_broken_screen_does_not_hold_the_answer", test_a_broken_screen_does_not_hold_the_answer},
            {"session_0_number_0_is_a_press", test_session_0_number_0_is_a_press},
            {"no_state_asks_nobody", test_no_state_asks_nobody})
