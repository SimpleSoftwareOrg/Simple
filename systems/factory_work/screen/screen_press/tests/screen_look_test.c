#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/factory_work/screen/screen_press/client_fixture.h"
#include "systems/factory_work/screen/screen_press/screen_press.h"
#include "systems/factory_work/screen/screen_press/skeleton_fixture.h"

enum { LOOK_COMPS = 8, LOOK_PROPS = 16, LOOK_DATA = 4, LOOK_TEXT = 131072, OUT_BYTES = 8192, SHORT_STATE = 23 };

typedef struct look_arena {
    a2ui_view_comp_t comps[LOOK_COMPS];
    a2ui_view_prop_t props[LOOK_PROPS];
    a2ui_view_data_t data[LOOK_DATA];
    char text[LOOK_TEXT];
} look_arena;

static const uint8_t SERVER_SHA[SHA256_BYTES] = {
    0x7f, 0x9b, 0x3a, 0xdf, 0x47, 0x9b, 0x9d, 0x9d, 0x51, 0x98, 0x8c, 0x10, 0x8c, 0x30, 0xba, 0x75,
    0x41, 0xaa, 0x5c, 0xc6, 0xaa, 0xbf, 0xdf, 0x4c, 0xb0, 0x4c, 0x69, 0x3e, 0x94, 0x47, 0x24, 0x92};

static const uint8_t CLIENT_SHA[SHA256_BYTES] = {
    0xc8, 0xff, 0x5e, 0x86, 0x38, 0xe5, 0xe9, 0xbf, 0xa1, 0x0e, 0x0d, 0xd4, 0xe8, 0x56, 0xa1, 0x00,
    0x7c, 0x1e, 0x7d, 0xfc, 0x72, 0x18, 0xd1, 0xb3, 0xbe, 0x43, 0xb3, 0xbf, 0x21, 0x55, 0x9b, 0x63};

static look_arena arenas[2];
static a2ui_view_surface_t before;
static a2ui_view_surface_t after;
static a2ui_view_scratch_t scratch;
static char out_room[OUT_BYTES];
static char want_room[OUT_BYTES];
static core_buf_t out;

static void init_surface(a2ui_view_surface_t *surface, look_arena *arena) {
    a2ui_view_caps_t caps = {LOOK_COMPS, LOOK_PROPS, LOOK_DATA, LOOK_TEXT};
    a2ui_view_mem_t mem = {arena->comps, arena->props, arena->data, arena->text};
    (void)a2ui_view_init(surface, &caps, &mem);
}

static a2ui_view_rc_t draw(a2ui_view_surface_t *surface, const void *state, uint32_t bytes, uint32_t index) {
    uiscreens_draw request = {.state = state, .bytes = bytes, .surface = index, .out = surface, .scratch = &scratch};
    a2ui_view_reset(surface);
    return screen_press_look.render(&request);
}

static a2ui_view_rc_t draw_count(a2ui_view_surface_t *surface, int64_t presses) {
    screen_count count = {.presses = presses};
    return draw(surface, &count, sizeof count, 0);
}

static void open_look(void) {
    init_surface(&before, &arenas[0]);
    init_surface(&after, &arenas[1]);
    (void)core_buf_init(&out, out_room, sizeof out_room);
}

static size_t line_end(size_t lines) {
    size_t seen = 0;
    for (size_t index = 0; index < skeleton_fixture_len; index++) {
        if (skeleton_fixture[index] != '\n') continue;
        seen++;
        if (seen == lines) return index + 1u;
    }
    return 0;
}

static void t_fixture_is_jui_skeleton(ctest_t *test) {
    uint8_t got[SHA256_BYTES];
    CHECK(test, sha256_of(skeleton_fixture, skeleton_fixture_len, got));
    CHECK_EQ_MEM(test, got, sizeof got, SERVER_SHA, sizeof SERVER_SHA);
    CHECK_EQ_U64(test, line_end(4), skeleton_fixture_len);
    CHECK(test, sha256_of(client_fixture, client_fixture_len, got));
    CHECK_EQ_MEM(test, got, sizeof got, CLIENT_SHA, sizeof CLIENT_SHA);
}

static void t_full_at_zero_is_the_first_three_lines(ctest_t *test) {
    open_look();
    CHECK_EQ_I64(test, draw_count(&before, 0), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_emit_full(&before, &scratch, &out), A2UI_VIEW_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), skeleton_fixture, line_end(3));
}

static void t_one_press_is_line_four(ctest_t *test) {
    size_t three = line_end(3);
    open_look();
    CHECK_EQ_I64(test, draw_count(&before, 0), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, draw_count(&after, 1), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&before, &after, &scratch, &out), A2UI_VIEW_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), skeleton_fixture + three, line_end(4) - three);
}

static void t_second_press_changes_only_the_value(ctest_t *test) {
    size_t three = line_end(3);
    size_t four = line_end(4) - three;
    memcpy(want_room, skeleton_fixture + three, four);
    want_room[four - 4u] = '2';
    open_look();
    CHECK_EQ_I64(test, draw_count(&before, 1), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, draw_count(&after, 2), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_emit_diff(&before, &after, &scratch, &out), A2UI_VIEW_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), want_room, four);
}

static void t_no_state_draws_zero(ctest_t *test) {
    open_look();
    CHECK_EQ_I64(test, draw(&before, NULL, 0, 0), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, a2ui_view_emit_full(&before, &scratch, &out), A2UI_VIEW_OK);
    CHECK_EQ_MEM(test, core_buf_str(&out).ptr, core_buf_len(&out), skeleton_fixture, line_end(3));
}

static void t_wrong_state_size_is_refused(ctest_t *test) {
    screen_count count = {.presses = 1};
    open_look();
    CHECK_EQ_I64(test, draw(&before, &count, SHORT_STATE, 0), A2UI_VIEW_BAD_ARG);
}

static void t_other_surfaces_are_absent(ctest_t *test) {
    screen_count count = {.presses = 1};
    open_look();
    CHECK_EQ_I64(test, draw(&before, &count, sizeof count, 1), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, before.surface_id.len, 0);
}

CTEST_SUITE("screen_look",
            {"fixture_is_jui_skeleton", t_fixture_is_jui_skeleton},
            {"full_at_zero_is_the_first_three_lines", t_full_at_zero_is_the_first_three_lines},
            {"one_press_is_line_four", t_one_press_is_line_four},
            {"second_press_changes_only_the_value", t_second_press_changes_only_the_value},
            {"no_state_draws_zero", t_no_state_draws_zero},
            {"wrong_state_size_is_refused", t_wrong_state_size_is_refused},
            {"other_surfaces_are_absent", t_other_surfaces_are_absent})
