#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/viewerscreens/tests/viewerlook.h"

enum { TEST_PERSON_ALICE = 101, TEST_PERSON_BOB = 202 };

static const uint64_t TEST_SESSION = UINT64_C(0x0123456789abcdef);
static const char ALICE_LAYOUT[] = "layout_alice_private_9911";
static const char ALICE_SECRET[] = "\"secret_alice_token_8822\"";
static const char ALICE_NEEDLE[] = "secret_alice_token_8822";
static const char BOB_LAYOUT[] = "layout_bob_public_3344";

static viewerlook_room room;
static viewerscreens_slot fresh_slot;
static viewerscreens screens;
static viewerlook_state state;
static char unit[VIEWERSCREENS_UNIT_ROOM];
static char pad_room[VIEWERLOOK_PAD_ROOM];
static char layout_room[VIEWERSCREENS_LAYOUT_MAX + 4];
static char want_room[VIEWERSCREENS_UNIT_ROOM];
static core_buf_t want;

static const uint64_t DEFAULT_MARKS[VIEWERLOOK_SURFACES] = {VIEWERLOOK_MARK_MAIN, VIEWERLOOK_MARK_SECOND};

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

static bool start(uint32_t slot_count, uint32_t surfaces, const uint64_t *marks, const viewerscreens_look *look) {
    viewerlook_setup setup = {
        .look = look,
        .surface_marks = marks,
        .slot_count = slot_count,
        .surface_count = surfaces
    };
    memset(&state, 0, sizeof state);
    viewerlook_reset_calls();
    (void)core_buf_init(&want, want_room, sizeof want_room);
    return viewerlook_init(&room, &screens, &setup);
}

static bool join_slot(uint32_t slot, uint64_t person, const char *layout) {
    viewerscreens_viewer viewer = {.person = person, .layout = text_of(layout)};
    return viewerscreens_join(&screens, slot, &viewer);
}

static void refresh_slot(uint32_t slot, uint64_t changed) {
    viewerscreens_step step = {.state = &state, .bytes = sizeof state, .changed = changed};
    viewerscreens_refresh(&screens, slot, &step);
}

static void refresh_all(uint64_t changed) {
    viewerscreens_step step = {.state = &state, .bytes = sizeof state, .changed = changed};
    viewerscreens_refresh_all(&screens, &step);
}

static viewerscreens_rc next_in(uint32_t slot, uint32_t room_bytes, viewerscreens_out *out) {
    *out = (viewerscreens_out){.bytes = unit, .cap = sizeof unit, .room = room_bytes};
    return viewerscreens_next(&screens, slot, out);
}

static bool unit_has(uint32_t slot, const char *needle) {
    viewerscreens_out out;
    if (next_in(slot, VIEWERSCREENS_UNIT_MAX, &out) != VIEWERSCREENS_UNIT) return false;
    return viewerlook_has_bytes(out.bytes, out.len, needle);
}

static void expect_none(ctest_t *test, uint32_t slot) {
    viewerscreens_out out;
    CHECK_EQ_I64(test, next_in(slot, VIEWERSCREENS_UNIT_MAX, &out), VIEWERSCREENS_NONE);
    CHECK_EQ_U64(test, out.len, 0u);
}

static bool arena_has(const viewerlook_arena *arena, const char *needle) {
    return viewerlook_has_bytes(arena->comps, sizeof arena->comps, needle) ||
           viewerlook_has_bytes(arena->props, sizeof arena->props, needle) ||
           viewerlook_has_bytes(arena->data, sizeof arena->data, needle) ||
           viewerlook_has_bytes(arena->text, sizeof arena->text, needle);
}

static bool slot_memory_has(uint32_t slot, uint32_t surfaces, const char *needle) {
    if (viewerlook_has_bytes(&room.slots[slot], sizeof room.slots[slot], needle)) return true;
    if (viewerlook_has_bytes(&room.scratch, sizeof room.scratch, needle)) return true;
    for (uint32_t idx = 0u; idx < surfaces; idx++) {
        uint32_t pos = slot * surfaces + idx;
        if (arena_has(&room.held_arenas[pos], needle)) return true;
        if (arena_has(&room.next_arenas[pos], needle)) return true;
    }
    return false;
}

static void check_arena_used(ctest_t *test, const viewerlook_arena *arena) {
    CHECK(test, !viewerlook_all_zero(arena->comps, sizeof arena->comps));
    CHECK(test, !viewerlook_all_zero(arena->props, sizeof arena->props));
    CHECK(test, !viewerlook_all_zero(arena->data, sizeof arena->data));
    CHECK(test, !viewerlook_all_zero(arena->text, sizeof arena->text));
}

static void check_pages_used(ctest_t *test, uint32_t slot) {
    CHECK(test, !viewerlook_all_zero(&room.scratch, sizeof room.scratch));
    for (uint32_t idx = 0u; idx < VIEWERLOOK_SURFACES; idx++) {
        uint32_t pos = slot * VIEWERLOOK_SURFACES + idx;
        check_arena_used(test, &room.held_arenas[pos]);
        check_arena_used(test, &room.next_arenas[pos]);
        CHECK(test, !viewerlook_surface_clean(&room.held[pos]));
        CHECK(test, !viewerlook_surface_clean(&room.next[pos]));
    }
}

static void check_pages_clean(ctest_t *test, uint32_t slot, uint32_t surfaces) {
    CHECK(test, viewerlook_all_zero(&room.scratch, sizeof room.scratch));
    for (uint32_t idx = 0u; idx < surfaces; idx++) {
        uint32_t pos = slot * surfaces + idx;
        CHECK(test, viewerlook_arena_clean(&room.held_arenas[pos]));
        CHECK(test, viewerlook_arena_clean(&room.next_arenas[pos]));
        CHECK(test, viewerlook_surface_clean(&room.held[pos]));
        CHECK(test, viewerlook_surface_clean(&room.next[pos]));
    }
}

static void check_slot_fresh(ctest_t *test, uint32_t slot, uint64_t person, const char *layout) {
    size_t len = strlen(layout);
    memset(&fresh_slot, 0, sizeof fresh_slot);
    fresh_slot.active = true;
    fresh_slot.person = person;
    fresh_slot.layout_len = len;
    memcpy(fresh_slot.layout, layout, len);
    CHECK_EQ_MEM(test, &room.slots[slot], sizeof room.slots[slot], &fresh_slot, sizeof fresh_slot);
}

static void drain_check_absent(ctest_t *test, uint32_t slot, const char *forbidden) {
    uint32_t seen = 0u;
    for (uint32_t step = 0u; step < 8u; step++) {
        viewerscreens_out out;
        viewerscreens_rc said = next_in(slot, VIEWERSCREENS_UNIT_MAX, &out);
        if (said == VIEWERSCREENS_NONE) break;
        CHECK_EQ_I64(test, said, VIEWERSCREENS_UNIT);
        CHECK(test, !viewerlook_has_bytes(out.bytes, out.len, forbidden));
        CHECK(test, !viewerlook_has_bytes(out.bytes, out.len, "\"juiAnswered\""));
        seen++;
    }
    CHECK(test, seen > 0u);
}

static void setup_alice(ctest_t *test, uint32_t slot) {
    state.second = 1u;
    state.secret_person = TEST_PERSON_ALICE;
    state.secret = text_of(ALICE_SECRET);
    state.named[slot] = true;
    state.named_person[slot] = TEST_PERSON_ALICE;
    state.press[slot] = (a2ui_press_t){TEST_SESSION, 9u};
    CHECK(test, join_slot(slot, TEST_PERSON_ALICE, ALICE_LAYOUT));
    refresh_slot(slot, VIEWERLOOK_MARK_MAIN | VIEWERLOOK_MARK_SECOND);
    refresh_slot(slot, VIEWERLOOK_MARK_MAIN | VIEWERLOOK_MARK_SECOND);
    CHECK(test, unit_has(slot, ALICE_NEEDLE));
    CHECK(test, unit_has(slot, "\"surfaceId\":\"second\""));
    CHECK(test, slot_memory_has(slot, VIEWERLOOK_SURFACES, ALICE_LAYOUT));
    CHECK(test, arena_has(&room.held_arenas[slot * VIEWERLOOK_SURFACES], ALICE_NEEDLE));
    CHECK(test, arena_has(&room.next_arenas[slot * VIEWERLOOK_SURFACES], ALICE_NEEDLE));
    check_pages_used(test, slot);
}

static void test_r1_a_slot_never_shows_the_last_person(ctest_t *test) {
    CHECK(test, start(2u, VIEWERLOOK_SURFACES, DEFAULT_MARKS, &viewerlook_answered_look));
    setup_alice(test, 0u);
    viewerscreens_leave(&screens, 0u);
    CHECK(test, !viewerscreens_active(&screens, 0u));
    CHECK(test, viewerlook_all_zero(&room.slots[0], sizeof room.slots[0]));
    check_pages_clean(test, 0u, VIEWERLOOK_SURFACES);
    CHECK(test, join_slot(0u, TEST_PERSON_BOB, BOB_LAYOUT));
    refresh_slot(0u, VIEWERLOOK_MARK_MAIN | VIEWERLOOK_MARK_SECOND);
    drain_check_absent(test, 0u, ALICE_NEEDLE);
    CHECK(test, !slot_memory_has(0u, VIEWERLOOK_SURFACES, ALICE_LAYOUT));
    CHECK(test, !slot_memory_has(0u, VIEWERLOOK_SURFACES, ALICE_NEEDLE));
}

static void test_r1_direct_join_wipes_previous_person(ctest_t *test) {
    CHECK(test, start(1u, VIEWERLOOK_SURFACES, DEFAULT_MARKS, &viewerlook_answered_look));
    setup_alice(test, 0u);
    CHECK(test, join_slot(0u, TEST_PERSON_BOB, BOB_LAYOUT));
    check_slot_fresh(test, 0u, TEST_PERSON_BOB, BOB_LAYOUT);
    check_pages_clean(test, 0u, VIEWERLOOK_SURFACES);
    refresh_slot(0u, VIEWERLOOK_MARK_MAIN);
    drain_check_absent(test, 0u, ALICE_NEEDLE);
}

static void test_init_wipes_stale_memory(ctest_t *test) {
    memset(&room.slots[0], 'Z', sizeof room.slots[0]);
    memset(&room.held_arenas[0], 'Z', sizeof room.held_arenas[0]);
    memset(&room.next_arenas[0], 'Z', sizeof room.next_arenas[0]);
    memset(&room.scratch, 'Z', sizeof room.scratch);
    CHECK(test, start(1u, 1u, DEFAULT_MARKS, &viewerlook_look));
    CHECK(test, viewerlook_all_zero(&room.slots[0], sizeof room.slots[0]));
    check_pages_clean(test, 0u, 1u);
}

static void test_a_change_elsewhere_draws_nothing(ctest_t *test) {
    const uint64_t unrelated = UINT64_C(1) << 17;
    CHECK(test, start(2u, VIEWERLOOK_SURFACES, DEFAULT_MARKS, &viewerlook_look));
    CHECK(test, join_slot(0u, TEST_PERSON_ALICE, "main"));
    CHECK(test, join_slot(1u, TEST_PERSON_BOB, "main"));
    refresh_all(0u);
    CHECK_EQ_U64(test, viewerlook_calls(), 4u);
    viewerlook_reset_calls();
    refresh_all(unrelated);
    CHECK_EQ_U64(test, viewerlook_calls(), 0u);
    refresh_all(VIEWERLOOK_MARK_MAIN);
    CHECK_EQ_U64(test, viewerlook_calls(), 2u);
    CHECK_EQ_U64(test, viewerlook_slot_calls(0u), 1u);
    CHECK_EQ_U64(test, viewerlook_slot_calls(1u), 1u);
    viewerlook_reset_calls();
    refresh_slot(0u, VIEWERLOOK_MARK_SECOND);
    CHECK_EQ_U64(test, viewerlook_calls(), 1u);
    CHECK_EQ_U64(test, viewerlook_slot_calls(0u), 1u);
    CHECK_EQ_U64(test, viewerlook_slot_calls(1u), 0u);
}

static void test_dynamic_marks_high_bit_and_static_surface(ctest_t *test) {
    CHECK(test, start(3u, 1u, NULL, &viewerlook_look));
    state.dynamic_marks = 1u;
    CHECK(test, join_slot(0u, 1u, "panel"));
    CHECK(test, join_slot(1u, 2u, "high"));
    CHECK(test, join_slot(2u, 3u, "static"));
    refresh_all(0u);
    CHECK_EQ_U64(test, viewerlook_calls(), 3u);
    viewerlook_reset_calls();
    refresh_all(VIEWERLOOK_MARK_PANEL);
    CHECK_EQ_U64(test, viewerlook_slot_calls(0u), 1u);
    CHECK_EQ_U64(test, viewerlook_slot_calls(1u), 0u);
    CHECK_EQ_U64(test, viewerlook_slot_calls(2u), 0u);
    viewerlook_reset_calls();
    refresh_all(VIEWERLOOK_MARK_HIGH);
    CHECK_EQ_U64(test, viewerlook_slot_calls(0u), 0u);
    CHECK_EQ_U64(test, viewerlook_slot_calls(1u), 1u);
    CHECK_EQ_U64(test, viewerlook_slot_calls(2u), 0u);
    viewerlook_reset_calls();
    refresh_all(VIEWERSCREENS_MARKS_ALL);
    CHECK_EQ_U64(test, viewerlook_slot_calls(2u), 0u);
}

static void test_set_layout_updates_and_redraws_even_static(ctest_t *test) {
    viewerscreens_viewer seen;
    CHECK(test, start(1u, 1u, NULL, &viewerlook_look));
    state.dynamic_marks = 1u;
    CHECK(test, join_slot(0u, 42u, "static"));
    refresh_slot(0u, 0u);
    CHECK(test, unit_has(0u, "\"static\""));
    expect_none(test, 0u);
    viewerlook_reset_calls();
    CHECK(test, viewerscreens_set_layout(&screens, 0u, text_of("panel")));
    CHECK(test, !viewerlook_has_bytes(room.slots[0].layout, sizeof room.slots[0].layout, "c"));
    CHECK(test, viewerscreens_viewer_of(&screens, 0u, &seen));
    CHECK(test, core_str_eq(seen.layout, text_of("panel")));
    refresh_slot(0u, 0u);
    CHECK_EQ_U64(test, viewerlook_calls(), 1u);
    CHECK(test, unit_has(0u, "\"panel\""));
    expect_none(test, 0u);
}

static void test_press_answered_when_nothing_changed(ctest_t *test) {
    const a2ui_press_t press = {TEST_SESSION, 7u};
    viewerscreens_out out;
    CHECK(test, start(1u, 1u, DEFAULT_MARKS, &viewerlook_answered_look));
    CHECK(test, join_slot(0u, TEST_PERSON_ALICE, "main"));
    refresh_slot(0u, 0u);
    CHECK(test, unit_has(0u, "\"surfaceId\":\"main\""));
    expect_none(test, 0u);
    state.named[0] = true;
    state.named_person[0] = TEST_PERSON_ALICE;
    state.press[0] = press;
    viewerlook_reset_calls();
    refresh_slot(0u, 0u);
    CHECK_EQ_U64(test, viewerlook_calls(), 0u);
    CHECK_EQ_I64(test, a2ui_encode_answered(&want, &press), A2UI_OUT_OK);
    CHECK_EQ_I64(test, next_in(0u, 10u, &out), VIEWERSCREENS_ROOM);
    CHECK_EQ_I64(test, next_in(0u, VIEWERSCREENS_UNIT_MAX, &out), VIEWERSCREENS_UNIT);
    CHECK_EQ_MEM(test, out.bytes, out.len, want_room, core_buf_len(&want));
    expect_none(test, 0u);
    refresh_slot(0u, 0u);
    expect_none(test, 0u);
}

static void test_init_count_limits(ctest_t *test) {
    viewerscreens_config config;
    CHECK(test, start(VIEWERSCREENS_SLOTS_MAX, 1u, DEFAULT_MARKS, &viewerlook_look));
    config = screens.config;
    config.slot_count = 0u;
    CHECK(test, !viewerscreens_init(&screens, &config));
    config.slot_count = VIEWERSCREENS_SLOTS_MAX + 1u;
    CHECK(test, !viewerscreens_init(&screens, &config));
    config = screens.config;
    config.surface_count = 0u;
    CHECK(test, !viewerscreens_init(&screens, &config));
    config.surface_count = VIEWERSCREENS_SURFACES_MAX + 1u;
    CHECK(test, !viewerscreens_init(&screens, &config));
    CHECK(test, start(VIEWERSCREENS_SLOTS_MAX, 1u, DEFAULT_MARKS, &viewerlook_look));
}

static void test_layout_and_slot_limits(ctest_t *test) {
    viewerscreens_viewer ok_viewer = {.person = 0u, .layout = text_of("")};
    viewerscreens_viewer big_viewer;
    viewerscreens_viewer seen;
    viewerscreens_out out;
    memset(layout_room, 'x', sizeof layout_room);
    CHECK(test, start(VIEWERSCREENS_SLOTS_MAX, 1u, DEFAULT_MARKS, &viewerlook_look));
    CHECK(test, viewerscreens_join(&screens, 0u, &ok_viewer));
    CHECK(test, viewerscreens_active(&screens, 0u));
    ok_viewer.layout = (core_str_t){layout_room, VIEWERSCREENS_LAYOUT_MAX};
    CHECK(test, viewerscreens_join(&screens, 1u, &ok_viewer));
    big_viewer = (viewerscreens_viewer){.person = 2u, .layout = {layout_room, VIEWERSCREENS_LAYOUT_MAX + 1u}};
    CHECK(test, !viewerscreens_join(&screens, 1u, &big_viewer));
    CHECK(test, viewerscreens_viewer_of(&screens, 1u, &seen));
    CHECK_EQ_U64(test, seen.person, 0u);
    CHECK_EQ_U64(test, seen.layout.len, VIEWERSCREENS_LAYOUT_MAX);
    CHECK(test, !viewerscreens_set_layout(&screens, 1u, big_viewer.layout));
    CHECK(test, !viewerscreens_set_layout(&screens, 2u, text_of("abc")));
    CHECK_EQ_I64(test, next_in(VIEWERSCREENS_SLOTS_MAX, VIEWERSCREENS_UNIT_MAX, &out), VIEWERSCREENS_NONE);
    CHECK(test, !viewerscreens_active(&screens, VIEWERSCREENS_SLOTS_MAX));
    CHECK_EQ_U64(test, viewerscreens_skipped(&screens, VIEWERSCREENS_SLOTS_MAX), 0u);
    CHECK_EQ_U64(test, viewerscreens_gen(&screens, VIEWERSCREENS_SLOTS_MAX), 0u);
}

static void test_room_skip_broken_long_id_and_oversized(ctest_t *test) {
    viewerscreens_out out;
    CHECK(test, start(3u, VIEWERLOOK_SURFACES, DEFAULT_MARKS, &viewerlook_look));
    CHECK(test, join_slot(0u, 1u, "main"));
    CHECK(test, join_slot(1u, 2u, "main"));
    CHECK(test, join_slot(2u, 3u, "main"));
    state.second = 1u;
    state.long_id = 1u;
    refresh_slot(0u, VIEWERLOOK_MARK_MAIN | VIEWERLOOK_MARK_SECOND);
    CHECK_EQ_I64(test, next_in(0u, 10u, &out), VIEWERSCREENS_ROOM);
    CHECK_EQ_U64(test, viewerscreens_skipped(&screens, 0u), 0u);
    CHECK(test, unit_has(0u, "\"surfaceId\":\"main\""));
    expect_none(test, 0u);
    CHECK_EQ_U64(test, viewerscreens_skipped(&screens, 0u), 1u);
    state.long_id = 0u;
    state.broken = 1u;
    refresh_slot(1u, VIEWERLOOK_MARK_MAIN | VIEWERLOOK_MARK_SECOND);
    expect_none(test, 1u);
    CHECK_EQ_U64(test, viewerscreens_skipped(&screens, 1u), 2u);
    state.broken = 0u;
    state.second = 0u;
    state.pad = viewerlook_pad(pad_room, VIEWERLOOK_PAD_MAX, 0);
    state.twice = 1u;
    refresh_slot(2u, VIEWERLOOK_MARK_MAIN);
    expect_none(test, 2u);
    CHECK_EQ_U64(test, viewerscreens_skipped(&screens, 2u), 1u);
}

static void test_absent_surface_deleted_and_refresh_null_state(ctest_t *test) {
    viewerscreens_step empty_step = {.state = NULL, .bytes = 0u, .changed = VIEWERLOOK_MARK_MAIN};
    CHECK(test, start(1u, VIEWERLOOK_SURFACES, DEFAULT_MARKS, &viewerlook_answered_look));
    CHECK(test, join_slot(0u, 5u, "main"));
    state.second = 1u;
    refresh_slot(0u, VIEWERLOOK_MARK_MAIN | VIEWERLOOK_MARK_SECOND);
    CHECK(test, unit_has(0u, "\"surfaceId\":\"main\""));
    CHECK(test, unit_has(0u, "\"surfaceId\":\"second\""));
    expect_none(test, 0u);
    state.second = 0u;
    refresh_slot(0u, VIEWERLOOK_MARK_SECOND);
    CHECK(test, unit_has(0u, "\"deleteSurface\""));
    expect_none(test, 0u);
    state.named[0] = true;
    state.named_person[0] = 5u;
    state.press[0] = (a2ui_press_t){TEST_SESSION, 1u};
    viewerlook_reset_calls();
    viewerscreens_refresh(&screens, 0u, &empty_step);
    CHECK_EQ_U64(test, viewerlook_answered_calls(), 0u);
    expect_none(test, 0u);
    CHECK_EQ_U64(test, viewerscreens_skipped(&screens, 0u), 1u);
}

static void test_init_refuses_bad_pointers_and_overflow(ctest_t *test) {
    viewerscreens_config config;
    a2ui_view_surface_t bad_surface;
    a2ui_view_caps_t bad_caps = {SIZE_MAX, 0u, 0u, 0u};
    a2ui_view_mem_t bad_mem = {room.held_arenas[0].comps, NULL, NULL, NULL};
    CHECK(test, start(1u, 1u, DEFAULT_MARKS, &viewerlook_look));
    config = screens.config;
    CHECK(test, !viewerscreens_init(NULL, &config));
    CHECK(test, !viewerscreens_init(&screens, NULL));
    config.look = NULL;
    CHECK(test, !viewerscreens_init(&screens, &config));
    config = screens.config;
    config.scratch = NULL;
    CHECK(test, !viewerscreens_init(&screens, &config));
    config = screens.config;
    config.slots = NULL;
    CHECK(test, !viewerscreens_init(&screens, &config));
    config = screens.config;
    memset(&bad_surface, 0, sizeof bad_surface);
    bad_surface.caps = bad_caps;
    bad_surface.mem = bad_mem;
    config.held = &bad_surface;
    CHECK(test, !viewerscreens_init(&screens, &config));
}

CTEST_SUITE("viewerscreens",
            {"r1_a_slot_never_shows_the_last_person", test_r1_a_slot_never_shows_the_last_person},
            {"r1_direct_join_wipes_previous_person", test_r1_direct_join_wipes_previous_person},
            {"init_wipes_stale_memory", test_init_wipes_stale_memory},
            {"a_change_elsewhere_draws_nothing", test_a_change_elsewhere_draws_nothing},
            {"dynamic_marks_high_bit_and_static_surface", test_dynamic_marks_high_bit_and_static_surface},
            {"set_layout_updates_and_redraws_even_static", test_set_layout_updates_and_redraws_even_static},
            {"press_answered_when_nothing_changed", test_press_answered_when_nothing_changed},
            {"init_count_limits", test_init_count_limits},
            {"layout_and_slot_limits", test_layout_and_slot_limits},
            {"room_skip_broken_long_id_and_oversized", test_room_skip_broken_long_id_and_oversized},
            {"absent_surface_deleted_and_refresh_null_state", test_absent_surface_deleted_and_refresh_null_state},
            {"init_refuses_bad_pointers_and_overflow", test_init_refuses_bad_pointers_and_overflow})
