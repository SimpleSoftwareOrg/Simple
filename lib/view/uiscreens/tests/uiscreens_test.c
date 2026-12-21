#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/uiscreens/tests/uilook.h"

static uilook_room room;
static uiscreens screens;
static uilook_state state;
static char unit[UISCREENS_UNIT_ROOM];
static char want_room[UISCREENS_UNIT_ROOM];
static char pad_room[UILOOK_PAD_ROOM];
static core_buf_t want;

static bool start(uint32_t surfaces) {
    memset(&state, 0, sizeof state);
    (void)core_buf_init(&want, want_room, sizeof want_room);
    return uilook_init(&room, &screens, &uilook_look, surfaces);
}

static void redraw(int64_t count) {
    state.count = count;
    uiscreens_refresh(&screens, &state, sizeof state);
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
    CHECK_EQ_U64(test, out.len, 0);
}

static bool unit_has(uint32_t slot, const char *text) {
    uiscreens_out out;
    if (next_in(slot, UISCREENS_UNIT_MAX, &out) != UISCREENS_UNIT) return false;
    return core_str_find((core_str_t){out.bytes, out.len}, core_str_from_cstr(text)) != CORE_NPOS;
}

static void t_full_then_diff_then_nothing(ctest_t *test) {
    CHECK(test, start(1));
    redraw(0);
    uilook_full(&want, 0);
    expect_want(test, 0);
    expect_none(test, 0);
    redraw(1);
    uilook_diff(&want, 1);
    expect_want(test, 0);
    redraw(2);
    uilook_diff(&want, 2);
    expect_want(test, 0);
    expect_none(test, 0);
    CHECK_EQ_U64(test, screens.open[0].gens[0], 3);
    CHECK_EQ_U64(test, uiscreens_gen(&screens), 3);
}

static void t_generation_zero_gives_none(ctest_t *test) {
    CHECK(test, start(1));
    expect_none(test, 0);
    CHECK_EQ_U64(test, uiscreens_gen(&screens), 0);
}

static void t_new_slot_gets_full_at_latest(ctest_t *test) {
    CHECK(test, start(1));
    redraw(0);
    uilook_full(&want, 0);
    expect_want(test, 0);
    redraw(5);
    uilook_diff(&want, 5);
    expect_want(test, 0);
    uilook_full(&want, 5);
    expect_want(test, 1);
}

static void t_room_too_small_changes_nothing(ctest_t *test) {
    uiscreens_out out;
    CHECK(test, start(1));
    redraw(0);
    CHECK_EQ_I64(test, next_in(0, 10, &out), UISCREENS_ROOM);
    CHECK_EQ_U64(test, screens.open[0].gens[0], 0);
    CHECK_EQ_U64(test, uiscreens_skipped(&screens, 0), 0);
    uilook_full(&want, 0);
    expect_want(test, 0);
}

static void t_behind_two_generations_resends_delete_then_full(ctest_t *test) {
    CHECK(test, start(1));
    redraw(0);
    uilook_full(&want, 0);
    expect_want(test, 0);
    redraw(1);
    redraw(2);
    uilook_delete(&want, "skeleton");
    uilook_full(&want, 2);
    expect_want(test, 0);
}

static void t_absent_surface_deleted_once(ctest_t *test) {
    CHECK(test, start(2));
    state.second = 1;
    redraw(0);
    uilook_full(&want, 0);
    expect_want(test, 0);
    CHECK(test, unit_has(0, "\"surfaceId\":\"second\""));
    expect_none(test, 0);
    state.second = 0;
    redraw(0);
    uilook_delete(&want, "second");
    expect_want(test, 0);
    expect_none(test, 0);
}

static void t_padded_surface_fits_one_unit(ctest_t *test) {
    uiscreens_out out;
    CHECK(test, start(1));
    state.pad = uilook_pad(pad_room, UILOOK_PAD_MAX, 0);
    redraw(0);
    CHECK_EQ_I64(test, next_in(0, UISCREENS_UNIT_MAX, &out), UISCREENS_UNIT);
    CHECK(test, out.len > UILOOK_PAD_MAX);
    CHECK(test, core_str_find((core_str_t){out.bytes, out.len}, core_str_from_cstr("\"pad\":\"aaaa")) != CORE_NPOS);
}

static void t_oversized_surface_skipped_once(ctest_t *test) {
    CHECK(test, start(1));
    state.pad = uilook_pad(pad_room, UILOOK_PAD_MAX, 0);
    state.twice = 1;
    redraw(0);
    expect_none(test, 0);
    CHECK_EQ_U64(test, uiscreens_skipped(&screens, 0), 1);
    redraw(1);
    expect_none(test, 0);
    CHECK_EQ_U64(test, uiscreens_skipped(&screens, 0), 1);
}

static void t_long_id_skipped_others_sent(ctest_t *test) {
    CHECK(test, start(2));
    state.second = 1;
    state.long_id = 1;
    redraw(0);
    uilook_full(&want, 0);
    expect_want(test, 0);
    expect_none(test, 0);
    CHECK_EQ_U64(test, uiscreens_skipped(&screens, 0), 1);
}

static void t_broken_render_skipped(ctest_t *test) {
    CHECK(test, start(1));
    state.broken = 1;
    redraw(0);
    expect_none(test, 0);
    CHECK_EQ_U64(test, uiscreens_skipped(&screens, 0), 1);
    state.broken = 0;
    redraw(1);
    expect_none(test, 0);
    CHECK_EQ_U64(test, uiscreens_skipped(&screens, 0), 1);
}

static void t_reset_starts_new_session(ctest_t *test) {
    CHECK(test, start(1));
    redraw(0);
    uilook_full(&want, 0);
    expect_want(test, 0);
    redraw(1);
    uiscreens_reset(&screens, 0);
    uilook_full(&want, 1);
    expect_want(test, 0);
    CHECK_EQ_U64(test, uiscreens_skipped(&screens, 0), 0);
}

static void t_init_refuses_bad_config(ctest_t *test) {
    uiscreens_config config = {.look = &uilook_look, .held = room.held, .next = room.next, .scratch = &room.scratch,
                               .surface_count = 1};
    uiscreens_config bad = config;
    CHECK(test, start(1));
    CHECK(test, uiscreens_init(&screens, &config));
    CHECK(test, !uiscreens_init(NULL, &config));
    CHECK(test, !uiscreens_init(&screens, NULL));
    bad.surface_count = 0;
    CHECK(test, !uiscreens_init(&screens, &bad));
    bad.surface_count = UISCREENS_SURFACES + 1;
    CHECK(test, !uiscreens_init(&screens, &bad));
    bad = config;
    bad.look = NULL;
    CHECK(test, !uiscreens_init(&screens, &bad));
    bad = config;
    bad.scratch = NULL;
    CHECK(test, !uiscreens_init(&screens, &bad));
    CHECK(test, !uilook_init(&room, &screens, &uilook_look, UILOOK_SURFACES + 1));
}

static void t_slot_out_of_range(ctest_t *test) {
    uiscreens_out out;
    CHECK(test, start(1));
    redraw(0);
    CHECK_EQ_I64(test, next_in(UISCREENS_SLOTS, UISCREENS_UNIT_MAX, &out), UISCREENS_NONE);
    CHECK_EQ_U64(test, uiscreens_skipped(&screens, UISCREENS_SLOTS), 0);
    uiscreens_reset(&screens, UISCREENS_SLOTS);
    CHECK_EQ_I64(test, uiscreens_next(NULL, 0, &out), UISCREENS_NONE);
    CHECK_EQ_I64(test, uiscreens_next(&screens, 0, NULL), UISCREENS_NONE);
    CHECK_EQ_U64(test, uiscreens_gen(NULL), 0);
}

static void t_refresh_without_state_marks_broken(ctest_t *test) {
    CHECK(test, start(1));
    uiscreens_refresh(&screens, NULL, 0);
    expect_none(test, 0);
    CHECK_EQ_U64(test, uiscreens_skipped(&screens, 0), 1);
}

CTEST_SUITE("uiscreens",
            {"full_then_diff_then_nothing", t_full_then_diff_then_nothing},
            {"generation_zero_gives_none", t_generation_zero_gives_none},
            {"new_slot_gets_full_at_latest", t_new_slot_gets_full_at_latest},
            {"room_too_small_changes_nothing", t_room_too_small_changes_nothing},
            {"behind_two_generations_resends_delete_then_full", t_behind_two_generations_resends_delete_then_full},
            {"absent_surface_deleted_once", t_absent_surface_deleted_once},
            {"padded_surface_fits_one_unit", t_padded_surface_fits_one_unit},
            {"oversized_surface_skipped_once", t_oversized_surface_skipped_once},
            {"long_id_skipped_others_sent", t_long_id_skipped_others_sent},
            {"broken_render_skipped", t_broken_render_skipped},
            {"reset_starts_new_session", t_reset_starts_new_session},
            {"init_refuses_bad_config", t_init_refuses_bad_config},
            {"slot_out_of_range", t_slot_out_of_range},
            {"refresh_without_state_marks_broken", t_refresh_without_state_marks_broken})
