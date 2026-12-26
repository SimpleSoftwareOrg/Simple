#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/viewerscreens/tests/viewerlook.h"

enum { TEST_PERSON_ONE = 101, TEST_PERSON_TWO = 202 };
enum { MINI_COMPS = 4, MINI_PROPS = 4, MINI_DATA = 4, MINI_TEXT = 256 };

typedef struct mini_arena {
    a2ui_view_comp_t comps[MINI_COMPS];
    a2ui_view_prop_t props[MINI_PROPS];
    a2ui_view_data_t data[MINI_DATA];
    char text[MINI_TEXT];
} mini_arena;

static const uint64_t TEST_SESSION = UINT64_C(0x0123456789abcdef);
static const uint64_t EDGE_MARKS[VIEWERLOOK_SURFACES] = {VIEWERLOOK_MARK_MAIN, VIEWERLOOK_MARK_SECOND};

static viewerlook_room edge_room;
static viewerscreens edge_screens;
static viewerlook_state edge_state;
static char edge_unit[VIEWERSCREENS_UNIT_ROOM];
static char edge_big_unit[VIEWERSCREENS_UNIT_MAX * 2u];
static char edge_pad_room[VIEWERLOOK_PAD_ROOM];
static char edge_layout[VIEWERSCREENS_LAYOUT_MAX];
static viewerscreens_slot max_slots[1];
static a2ui_view_surface_t max_held[VIEWERSCREENS_SURFACES_MAX];
static a2ui_view_surface_t max_next[VIEWERSCREENS_SURFACES_MAX];
static mini_arena max_held_arenas[VIEWERSCREENS_SURFACES_MAX];
static mini_arena max_next_arenas[VIEWERSCREENS_SURFACES_MAX];

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static bool start_edges(uint32_t slot_count, uint32_t surfaces, const viewerscreens_look *look) {
    viewerlook_setup setup = {
        .look = look,
        .surface_marks = EDGE_MARKS,
        .slot_count = slot_count,
        .surface_count = surfaces
    };
    memset(&edge_state, 0, sizeof edge_state);
    viewerlook_reset_calls();
    return viewerlook_init(&edge_room, &edge_screens, &setup);
}

static bool join_edge(uint32_t slot, uint64_t person, const char *layout) {
    viewerscreens_viewer viewer = {.person = person, .layout = text_of(layout)};
    return viewerscreens_join(&edge_screens, slot, &viewer);
}

static void refresh_edge(uint32_t slot, uint64_t changed) {
    viewerscreens_step step = {.state = &edge_state, .bytes = sizeof edge_state, .changed = changed};
    viewerscreens_refresh(&edge_screens, slot, &step);
}

static viewerscreens_rc next_edge(uint32_t slot, viewerscreens_out *out) {
    *out = (viewerscreens_out){.bytes = edge_unit, .cap = sizeof edge_unit, .room = VIEWERSCREENS_UNIT_MAX};
    return viewerscreens_next(&edge_screens, slot, out);
}

static viewerscreens_rc next_edge_big(uint32_t slot, viewerscreens_out *out) {
    *out = (viewerscreens_out){.bytes = edge_big_unit, .cap = sizeof edge_big_unit, .room = sizeof edge_big_unit};
    return viewerscreens_next(&edge_screens, slot, out);
}

static void expect_edge_none(ctest_t *test, uint32_t slot) {
    viewerscreens_out out;
    CHECK_EQ_I64(test, next_edge(slot, &out), VIEWERSCREENS_NONE);
    CHECK_EQ_U64(test, out.len, 0u);
}

static void refresh_twice_main(uint32_t pad_len, const char *secret_json) {
    edge_state.secret_person = 1u;
    edge_state.secret = text_of(secret_json);
    edge_state.twice = 1u;
    edge_state.pad = viewerlook_pad(edge_pad_room, pad_len, edge_state.count);
    edge_state.count++;
    refresh_edge(0u, VIEWERLOOK_MARK_MAIN);
    edge_state.count++;
    refresh_edge(0u, VIEWERLOOK_MARK_MAIN);
}

static void init_mini_arena(a2ui_view_surface_t *surface, mini_arena *arena) {
    a2ui_view_caps_t caps = {MINI_COMPS, MINI_PROPS, MINI_DATA, MINI_TEXT};
    a2ui_view_mem_t mem = {arena->comps, arena->props, arena->data, arena->text};
    (void)a2ui_view_init(surface, &caps, &mem);
}

static void check_diff_unit(ctest_t *test) {
    viewerscreens_out out;
    edge_state.count = 2;
    refresh_edge(0u, VIEWERLOOK_MARK_MAIN);
    CHECK_EQ_I64(test, next_edge(0u, &out), VIEWERSCREENS_UNIT);
    CHECK(test, viewerlook_has_bytes(out.bytes, out.len, "\"updateDataModel\""));
    CHECK(test, viewerlook_has_bytes(out.bytes, out.len, "\"value\":2"));
    CHECK(test, !viewerlook_has_bytes(out.bytes, out.len, "\"deleteSurface\""));
    CHECK(test, !viewerlook_has_bytes(out.bytes, out.len, "\"createSurface\""));
    expect_edge_none(test, 0u);
}

static void test_diff_emission_on_consecutive_refresh(ctest_t *test) {
    viewerscreens_out out;
    CHECK(test, start_edges(1u, 1u, &viewerlook_look));
    CHECK(test, join_edge(0u, TEST_PERSON_ONE, "main"));
    edge_state.count = 1;
    refresh_edge(0u, VIEWERLOOK_MARK_MAIN);
    CHECK_EQ_I64(test, next_edge(0u, &out), VIEWERSCREENS_UNIT);
    CHECK(test, viewerlook_has_bytes(out.bytes, out.len, "\"createSurface\""));
    check_diff_unit(test);
    edge_state.count = 3;
    refresh_edge(0u, VIEWERLOOK_MARK_MAIN);
    edge_state.count = 4;
    refresh_edge(0u, VIEWERLOOK_MARK_MAIN);
    CHECK_EQ_I64(test, next_edge(0u, &out), VIEWERSCREENS_UNIT);
    CHECK(test, viewerlook_has_bytes(out.bytes, out.len, "\"deleteSurface\""));
    CHECK(test, viewerlook_has_bytes(out.bytes, out.len, "\"createSurface\""));
    expect_edge_none(test, 0u);
}

static void test_init_surface_count_max(ctest_t *test) {
    viewerscreens_config config;
    memset(&edge_state, 0, sizeof edge_state);
    viewerlook_reset_calls();
    for (uint32_t idx = 0u; idx < VIEWERSCREENS_SURFACES_MAX; idx++) {
        init_mini_arena(&max_held[idx], &max_held_arenas[idx]);
        init_mini_arena(&max_next[idx], &max_next_arenas[idx]);
    }
    config = (viewerscreens_config){
        .look = &viewerlook_look,
        .slots = max_slots,
        .held = max_held,
        .next = max_next,
        .scratch = &edge_room.scratch,
        .slot_count = 1u,
        .surface_count = VIEWERSCREENS_SURFACES_MAX
    };
    CHECK(test, viewerscreens_init(&edge_screens, &config));
    CHECK(test, join_edge(0u, 1u, "main"));
    refresh_edge(0u, VIEWERLOOK_MARK_MAIN);
    CHECK_EQ_U64(test, viewerlook_calls(), VIEWERSCREENS_SURFACES_MAX);
    config.surface_count = VIEWERSCREENS_SURFACES_MAX + 1u;
    CHECK(test, !viewerscreens_init(&edge_screens, &config));
}

static void test_unit_max_boundary_with_large_cap(ctest_t *test) {
    viewerscreens_out out;
    uint32_t need;
    uint32_t exact_pad;
    const char *exact_secret;
    const char *over_secret;
    CHECK(test, start_edges(1u, 1u, &viewerlook_look));
    CHECK(test, join_edge(0u, 1u, "main"));
    refresh_edge(0u, VIEWERLOOK_MARK_MAIN);
    CHECK_EQ_I64(test, next_edge_big(0u, &out), VIEWERSCREENS_UNIT);
    refresh_twice_main(32000u, "\"\"");
    CHECK_EQ_I64(test, next_edge_big(0u, &out), VIEWERSCREENS_UNIT);
    CHECK(test, out.len < VIEWERSCREENS_UNIT_MAX);
    need = VIEWERSCREENS_UNIT_MAX - out.len;
    exact_pad = 32000u + need / 2u;
    exact_secret = (need & 1u) != 0u ? "\"a\"" : "\"\"";
    over_secret = (need & 1u) != 0u ? "\"aa\"" : "\"a\"";
    refresh_twice_main(exact_pad, exact_secret);
    CHECK_EQ_I64(test, next_edge_big(0u, &out), VIEWERSCREENS_UNIT);
    CHECK_EQ_U64(test, out.len, VIEWERSCREENS_UNIT_MAX);
    CHECK_EQ_U64(test, viewerscreens_skipped(&edge_screens, 0u), 0u);
    refresh_twice_main(exact_pad, over_secret);
    CHECK_EQ_I64(test, next_edge_big(0u, &out), VIEWERSCREENS_NONE);
    CHECK_EQ_U64(test, out.len, 0u);
    CHECK_EQ_U64(test, viewerscreens_skipped(&edge_screens, 0u), 1u);
}

static void test_id_max_limit(ctest_t *test) {
    viewerscreens_out out;
    CHECK(test, start_edges(2u, VIEWERLOOK_SURFACES, &viewerlook_look));
    CHECK(test, join_edge(0u, 1u, "main"));
    CHECK(test, join_edge(1u, 2u, "main"));
    edge_state.second = 1u;
    edge_state.long_id = 2u;
    refresh_edge(0u, VIEWERLOOK_MARK_SECOND);
    CHECK_EQ_I64(test, next_edge(0u, &out), VIEWERSCREENS_UNIT);
    CHECK_EQ_I64(test, next_edge(0u, &out), VIEWERSCREENS_UNIT);
    CHECK(test, viewerlook_has_bytes(out.bytes, out.len, "\"surfaceId\":\"abcdefghijklmnopqrstuvwxyz012345\""));
    CHECK_EQ_U64(test, viewerscreens_skipped(&edge_screens, 0u), 0u);
    edge_state.long_id = 1u;
    refresh_edge(1u, VIEWERLOOK_MARK_SECOND);
    CHECK_EQ_I64(test, next_edge(1u, &out), VIEWERSCREENS_UNIT);
    expect_edge_none(test, 1u);
    CHECK_EQ_U64(test, viewerscreens_skipped(&edge_screens, 1u), 1u);
}

static void test_skipped_surface_stays_skipped(ctest_t *test) {
    viewerscreens_out out;
    CHECK(test, start_edges(1u, VIEWERLOOK_SURFACES, &viewerlook_look));
    CHECK(test, join_edge(0u, TEST_PERSON_TWO, "main"));
    edge_state.second = 1u;
    edge_state.long_id = 1u;
    refresh_edge(0u, VIEWERLOOK_MARK_MAIN | VIEWERLOOK_MARK_SECOND);
    CHECK_EQ_I64(test, next_edge(0u, &out), VIEWERSCREENS_UNIT);
    expect_edge_none(test, 0u);
    CHECK_EQ_U64(test, viewerscreens_skipped(&edge_screens, 0u), 1u);
    edge_state.long_id = 0u;
    refresh_edge(0u, VIEWERLOOK_MARK_SECOND);
    expect_edge_none(test, 0u);
    CHECK_EQ_U64(test, viewerscreens_skipped(&edge_screens, 0u), 1u);
}

static void test_answered_false_clears_waiting_press(ctest_t *test) {
    viewerscreens_out out;
    CHECK(test, start_edges(1u, 1u, &viewerlook_answered_look));
    CHECK(test, join_edge(0u, TEST_PERSON_ONE, "main"));
    refresh_edge(0u, 0u);
    CHECK_EQ_I64(test, next_edge(0u, &out), VIEWERSCREENS_UNIT);
    edge_state.named[0] = true;
    edge_state.named_person[0] = TEST_PERSON_ONE;
    edge_state.press[0] = (a2ui_press_t){TEST_SESSION, 11u};
    refresh_edge(0u, 0u);
    edge_state.named[0] = false;
    refresh_edge(0u, 0u);
    expect_edge_none(test, 0u);
}

static void fill_edge_layout(void) {
    for (uint32_t place = 0u; place < VIEWERSCREENS_LAYOUT_MAX; place++) edge_layout[place] = "abcdefg"[place % 7u];
}

static void check_edge_layout(ctest_t *test, core_str_t expected) {
    viewerscreens_viewer seen;
    const char *kept = edge_room.slots[0].layout;
    CHECK(test, viewerscreens_viewer_of(&edge_screens, 0u, &seen));
    CHECK_EQ_U64(test, seen.person, TEST_PERSON_ONE);
    CHECK_EQ_MEM(test, seen.layout.ptr, seen.layout.len, expected.ptr, expected.len);
    CHECK(test, viewerlook_all_zero(kept + expected.len, VIEWERSCREENS_LAYOUT_MAX - expected.len));
}

static void test_rejoin_with_own_layout_keeps_it(ctest_t *test) {
    const core_str_t whole = {edge_layout, VIEWERSCREENS_LAYOUT_MAX};
    viewerscreens_viewer own = {.person = TEST_PERSON_ONE, .layout = whole};
    fill_edge_layout();
    CHECK(test, start_edges(1u, 1u, &viewerlook_look));
    CHECK(test, viewerscreens_join(&edge_screens, 0u, &own));
    CHECK(test, viewerscreens_viewer_of(&edge_screens, 0u, &own));
    CHECK(test, viewerscreens_join(&edge_screens, 0u, &own));
    check_edge_layout(test, whole);
    own.layout = (core_str_t){own.layout.ptr + 3u, 900u};
    CHECK(test, viewerscreens_join(&edge_screens, 0u, &own));
    check_edge_layout(test, (core_str_t){edge_layout + 3u, 900u});
}

static void test_set_layout_with_own_layout_keeps_it(ctest_t *test) {
    const core_str_t whole = {edge_layout, VIEWERSCREENS_LAYOUT_MAX};
    viewerscreens_viewer own = {.person = TEST_PERSON_ONE, .layout = whole};
    fill_edge_layout();
    CHECK(test, start_edges(1u, 1u, &viewerlook_look));
    CHECK(test, viewerscreens_join(&edge_screens, 0u, &own));
    CHECK(test, viewerscreens_viewer_of(&edge_screens, 0u, &own));
    CHECK(test, viewerscreens_set_layout(&edge_screens, 0u, own.layout));
    check_edge_layout(test, whole);
    CHECK(test, viewerscreens_set_layout(&edge_screens, 0u, (core_str_t){own.layout.ptr + 3u, 900u}));
    check_edge_layout(test, (core_str_t){edge_layout + 3u, 900u});
}

static void name_press(uint32_t input) {
    edge_state.named[0] = true;
    edge_state.named_person[0] = TEST_PERSON_ONE;
    edge_state.press[0] = (a2ui_press_t){TEST_SESSION, input};
}

static void expect_page_then_press(ctest_t *test, uint32_t input) {
    viewerscreens_out out;
    a2ui_press_t press = {0u, 0u};
    refresh_edge(0u, 0u);
    CHECK_EQ_I64(test, next_edge(0u, &out), VIEWERSCREENS_UNIT);
    CHECK(test, viewerlook_has_bytes(out.bytes, out.len, "\"createSurface\""));
    if (input != 0u) {
        CHECK_EQ_I64(test, next_edge(0u, &out), VIEWERSCREENS_UNIT);
        CHECK(test, a2ui_answered_of((core_str_t){out.bytes, out.len}, &press));
        CHECK_EQ_U64(test, press.input, input);
    }
    expect_edge_none(test, 0u);
}

static void test_leave_and_join_forget_the_last_press(ctest_t *test) {
    CHECK(test, start_edges(1u, 1u, &viewerlook_answered_look));
    CHECK(test, join_edge(0u, TEST_PERSON_ONE, "main"));
    name_press(11u);
    expect_page_then_press(test, 11u);
    viewerscreens_leave(&edge_screens, 0u);
    CHECK(test, join_edge(0u, TEST_PERSON_ONE, "main"));
    expect_page_then_press(test, 11u);
    CHECK(test, join_edge(0u, TEST_PERSON_ONE, "main"));
    expect_page_then_press(test, 11u);
}

static void test_press_dropped_by_the_application_is_not_told_again(ctest_t *test) {
    viewerscreens_out out;
    CHECK(test, start_edges(1u, 1u, &viewerlook_answered_look));
    CHECK(test, join_edge(0u, TEST_PERSON_ONE, "main"));
    name_press(11u);
    expect_page_then_press(test, 11u);
    viewerscreens_leave(&edge_screens, 0u);
    edge_state.named[0] = false;
    CHECK(test, join_edge(0u, TEST_PERSON_ONE, "main"));
    expect_page_then_press(test, 0u);
    name_press(12u);
    refresh_edge(0u, 0u);
    CHECK_EQ_I64(test, next_edge(0u, &out), VIEWERSCREENS_UNIT);
    CHECK(test, viewerlook_has_bytes(out.bytes, out.len, "\"juiAnswered\""));
    expect_edge_none(test, 0u);
}

CTEST_SUITE("viewerscreens_edges",
            {"diff_emission_on_consecutive_refresh", test_diff_emission_on_consecutive_refresh},
            {"init_surface_count_max", test_init_surface_count_max},
            {"unit_max_boundary_with_large_cap", test_unit_max_boundary_with_large_cap},
            {"id_max_limit", test_id_max_limit},
            {"skipped_surface_stays_skipped", test_skipped_surface_stays_skipped},
            {"answered_false_clears_waiting_press", test_answered_false_clears_waiting_press},
            {"rejoin_with_own_layout_keeps_it", test_rejoin_with_own_layout_keeps_it},
            {"set_layout_with_own_layout_keeps_it", test_set_layout_with_own_layout_keeps_it},
            {"leave_and_join_forget_the_last_press", test_leave_and_join_forget_the_last_press},
            {"press_dropped_by_the_application_is_not_told_again",
             test_press_dropped_by_the_application_is_not_told_again})
