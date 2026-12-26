#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/viewerscreens/tests/viewerlook.h"

enum {
    MODEL_STEPS = 100000,
    MODEL_SLOW_STEPS = 1000,
    MODEL_CHECK_EVERY = 2000,
    MODEL_STR_MAX = 64
};

static const uint64_t MODEL_MARKS[VIEWERLOOK_SURFACES] = {VIEWERLOOK_MARK_MAIN, VIEWERLOOK_MARK_SECOND};
static const uint64_t MODEL_SESSION = UINT64_C(0x1122334455667788);

typedef struct model_surf {
    bool exists;
    bool has_secret;
    bool has_extra;
    char surf_id[VIEWERSCREENS_ID_MAX];
    size_t surf_id_len;
    char layout[MODEL_STR_MAX];
    size_t layout_len;
    char secret[MODEL_STR_MAX];
    size_t secret_len;
    uint64_t count;
    uint64_t person;
    uint64_t second_count;
} model_surf;

typedef struct model_page {
    model_surf surf[VIEWERLOOK_SURFACES];
} model_page;

static viewerlook_room model_room;
static viewerscreens model_screens;
static viewerlook_state model_state;
static model_page client_pages[VIEWERSCREENS_SLOTS_MAX];
static model_page ref_page;
static char model_unit[VIEWERSCREENS_UNIT_ROOM];
static char ref_unit[VIEWERSCREENS_UNIT_ROOM];
static viewerlook_arena ref_arena;
static a2ui_view_surface_t ref_surface;
static a2ui_view_scratch_t ref_scratch;
static uint64_t rng_state;

static const char *LAYOUT_NAMES[4] = {"main", "compact", "wide", "focus"};
static const char *SECRET_VALS[4] = {"\"s_alpha\"", "\"s_beta\"", "\"s_gamma\"", "\"s_delta\""};

static uint64_t next_rand(void) {
    uint64_t val = rng_state;
    val ^= val << 13u;
    val ^= val >> 7u;
    val ^= val << 17u;
    rng_state = val;
    return val;
}

static bool copy_token(core_str_t src, char *dst, size_t cap, size_t *out_len) {
    if (src.len > cap) return false;
    if (src.len > 0u) memcpy(dst, src.ptr, src.len);
    *out_len = src.len;
    return true;
}

static bool parse_u64_prefix(core_str_t text, uint64_t *out_val) {
    uint64_t acc = 0u;
    size_t used = 0u;
    while (used < text.len && text.ptr[used] >= '0' && text.ptr[used] <= '9') {
        uint64_t digit = (uint64_t)(text.ptr[used] - '0');
        acc = acc * 10u + digit;
        used++;
    }
    if (used == 0u) return false;
    *out_val = acc;
    return true;
}

static bool parse_quoted_after(core_str_t line, const char *key, core_str_t *out_val) {
    size_t pos = core_str_find(line, core_str_from_cstr(key));
    core_str_t rest;
    size_t end;
    if (pos == CORE_NPOS) return false;
    pos += strlen(key);
    if (pos >= line.len) return false;
    rest = (core_str_t){line.ptr + pos, line.len - pos};
    end = core_str_find(rest, core_str_from_cstr("\""));
    if (end == CORE_NPOS) return false;
    *out_val = (core_str_t){rest.ptr, end};
    return true;
}

static bool parse_num_after(core_str_t line, const char *key, uint64_t *out_val) {
    size_t pos = core_str_find(line, core_str_from_cstr(key));
    if (pos == CORE_NPOS) return false;
    pos += strlen(key);
    if (pos >= line.len) return false;
    return parse_u64_prefix((core_str_t){line.ptr + pos, line.len - pos}, out_val);
}

static model_surf *surf_slot_for(model_page *page, core_str_t surf_id) {
    if (core_str_eq(surf_id, core_str_from_cstr("main"))) return &page->surf[0];
    if (core_str_eq(surf_id, core_str_from_cstr("second"))) return &page->surf[1];
    return NULL;
}

static void apply_create(model_surf *surf, core_str_t surf_id) {
    memset(surf, 0, sizeof *surf);
    surf->exists = true;
    (void)copy_token(surf_id, surf->surf_id, sizeof surf->surf_id, &surf->surf_id_len);
}

static void apply_components(model_surf *surf, core_str_t line) {
    core_str_t layout_val;
    if (core_str_find(line, core_str_from_cstr("\"id\":\"extra_note\"")) != CORE_NPOS) surf->has_extra = true;
    if (parse_quoted_after(line, "\"id\":\"person_text\",\"component\":\"Text\",\"text\":\"", &layout_val)) {
        (void)copy_token(layout_val, surf->layout, sizeof surf->layout, &surf->layout_len);
    }
}

static void apply_secret_update(model_surf *surf, core_str_t line) {
    core_str_t secret_val;
    if (core_str_find(line, core_str_from_cstr("\"path\":\"/secret\",\"value\":null")) != CORE_NPOS) {
        surf->has_secret = false;
        surf->secret_len = 0u;
        return;
    }
    if (parse_quoted_after(line, "\"path\":\"/secret\",\"value\":\"", &secret_val) ||
        parse_quoted_after(line, "\"secret\":\"", &secret_val)) {
        surf->has_secret = true;
        (void)copy_token(secret_val, surf->secret, sizeof surf->secret, &surf->secret_len);
    }
}

static void apply_data(model_surf *surf, core_str_t line) {
    uint64_t num = 0u;
    if (parse_num_after(line, "\"path\":\"/count\",\"value\":", &num) || parse_num_after(line, "\"count\":", &num)) {
        surf->count = num;
    }
    if (parse_num_after(line, "\"path\":\"/person\",\"value\":", &num) || parse_num_after(line, "\"person\":", &num)) {
        surf->person = num;
    }
    if (parse_num_after(line, "\"path\":\"/second\",\"value\":", &num) || parse_num_after(line, "\"second\":", &num)) {
        surf->second_count = num;
    }
    apply_secret_update(surf, line);
}

static void apply_line(model_page *page, core_str_t line) {
    core_str_t surf_id;
    model_surf *surf;
    if (line.len == 0u || core_str_find(line, core_str_from_cstr("\"juiAnswered\"")) != CORE_NPOS) return;
    if (!parse_quoted_after(line, "\"surfaceId\":\"", &surf_id)) return;
    surf = surf_slot_for(page, surf_id);
    if (surf == NULL) return;
    if (core_str_find(line, core_str_from_cstr("\"deleteSurface\"")) != CORE_NPOS) {
        memset(surf, 0, sizeof *surf);
        return;
    }
    if (core_str_find(line, core_str_from_cstr("\"createSurface\"")) != CORE_NPOS) {
        apply_create(surf, surf_id);
        return;
    }
    if (core_str_find(line, core_str_from_cstr("\"updateComponents\"")) != CORE_NPOS) {
        apply_components(surf, line);
        return;
    }
    if (core_str_find(line, core_str_from_cstr("\"updateDataModel\"")) != CORE_NPOS) {
        apply_data(surf, line);
    }
}

static void apply_unit(model_page *page, core_str_t unit) {
    core_str_t rest = unit;
    core_str_t line;
    core_str_t tail;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &tail)) {
        apply_line(page, line);
        rest = tail;
    }
}

static bool surf_meta_equal(const model_surf *left, const model_surf *right) {
    if (left->has_extra != right->has_extra || left->has_secret != right->has_secret) return false;
    if (left->count != right->count || left->person != right->person) return false;
    return left->second_count == right->second_count;
}

static bool surf_equal(const model_surf *left, const model_surf *right) {
    if (left->exists != right->exists) return false;
    if (!left->exists) return true;
    if (!surf_meta_equal(left, right)) return false;
    if (!core_str_eq((core_str_t){left->surf_id, left->surf_id_len},
                     (core_str_t){right->surf_id, right->surf_id_len})) return false;
    if (!core_str_eq((core_str_t){left->layout, left->layout_len},
                     (core_str_t){right->layout, right->layout_len})) return false;
    return !left->has_secret || core_str_eq((core_str_t){left->secret, left->secret_len},
                                            (core_str_t){right->secret, right->secret_len});
}

static void build_reference_page(ctest_t *test, uint32_t slot) {
    viewerscreens_viewer viewer;
    memset(&ref_page, 0, sizeof ref_page);
    if (!viewerscreens_viewer_of(&model_screens, slot, &viewer)) return;
    for (uint32_t idx = 0u; idx < VIEWERLOOK_SURFACES; idx++) {
        viewerscreens_draw draw = {
            .state = &model_state,
            .bytes = sizeof model_state,
            .slot = slot,
            .viewer = &viewer,
            .surface = idx,
            .marks = MODEL_MARKS[idx],
            .out = &ref_surface,
            .scratch = &ref_scratch
        };
        core_buf_t out_buf;
        a2ui_view_reset(&ref_surface);
        CHECK_EQ_I64(test, viewerlook_look.render(&draw), A2UI_VIEW_OK);
        if (ref_surface.surface_id.len == 0u) continue;
        (void)core_buf_init(&out_buf, ref_unit, sizeof ref_unit);
        CHECK_EQ_I64(test, a2ui_view_emit_full(&ref_surface, &ref_scratch, &out_buf), A2UI_VIEW_OK);
        apply_unit(&ref_page, core_buf_str(&out_buf));
    }
}

static void drain_slot(ctest_t *test, uint32_t slot, uint32_t max_units) {
    for (uint32_t step = 0u; step < max_units; step++) {
        viewerscreens_out out = {.bytes = model_unit, .cap = sizeof model_unit, .room = VIEWERSCREENS_UNIT_MAX};
        viewerscreens_rc said = viewerscreens_next(&model_screens, slot, &out);
        if (said == VIEWERSCREENS_NONE) return;
        CHECK_EQ_I64(test, said, VIEWERSCREENS_UNIT);
        apply_unit(&client_pages[slot], (core_str_t){out.bytes, out.len});
    }
}

static void check_all_match_reference(ctest_t *test) {
    viewerscreens_step step = {
        .state = &model_state,
        .bytes = sizeof model_state,
        .changed = MODEL_MARKS[0] | MODEL_MARKS[1]
    };
    viewerscreens_refresh_all(&model_screens, &step);
    for (uint32_t slot = 0u; slot < VIEWERSCREENS_SLOTS_MAX; slot++) {
        drain_slot(test, slot, 8u);
        build_reference_page(test, slot);
        for (uint32_t idx = 0u; idx < VIEWERLOOK_SURFACES; idx++) {
            CHECK(test, surf_equal(&client_pages[slot].surf[idx], &ref_page.surf[idx]));
        }
    }
}

static void step_join_or_leave(uint32_t slot, uint64_t pick) {
    if (pick == 0u) {
        viewerscreens_leave(&model_screens, slot);
        memset(&client_pages[slot], 0, sizeof client_pages[slot]);
        model_state.named[slot] = false;
        return;
    }
    if (pick == 1u) {
        uint64_t person = 1u + (next_rand() % 32u);
        const char *layout = LAYOUT_NAMES[next_rand() & 3u];
        viewerscreens_viewer viewer = {.person = person, .layout = core_str_from_cstr(layout)};
        (void)viewerscreens_join(&model_screens, slot, &viewer);
        memset(&client_pages[slot], 0, sizeof client_pages[slot]);
        model_state.named[slot] = false;
        return;
    }
    const char *layout = LAYOUT_NAMES[next_rand() & 3u];
    (void)viewerscreens_set_layout(&model_screens, slot, core_str_from_cstr(layout));
}

static void step_mutate_and_refresh(uint32_t slot, uint64_t pick) {
    uint64_t changed = 0u;
    viewerscreens_step step;
    if ((pick & 1u) != 0u) {
        model_state.count = (int64_t)(next_rand() % 100000u);
        model_state.extra = (uint32_t)(next_rand() & 1u);
        model_state.secret_person = 1u + (next_rand() % 32u);
        model_state.secret = core_str_from_cstr(SECRET_VALS[next_rand() & 3u]);
        changed |= MODEL_MARKS[0];
    }
    if ((pick & 2u) != 0u) {
        model_state.second = (uint32_t)(next_rand() & 1u);
        model_state.second_count = (int64_t)(next_rand() % 100000u);
        changed |= MODEL_MARKS[1];
    }
    if ((pick & 4u) != 0u) {
        viewerscreens_viewer viewer;
        if (viewerscreens_viewer_of(&model_screens, slot, &viewer)) {
            model_state.named[slot] = true;
            model_state.named_person[slot] = viewer.person;
            model_state.press[slot] = (a2ui_press_t){MODEL_SESSION, (uint32_t)(next_rand() & UINT32_MAX)};
        }
    }
    step = (viewerscreens_step){.state = &model_state, .bytes = sizeof model_state, .changed = changed};
    if ((pick & 8u) != 0u) {
        viewerscreens_refresh_all(&model_screens, &step);
    } else {
        viewerscreens_refresh(&model_screens, slot, &step);
    }
}

static void run_random_step(void) {
    uint64_t draw = next_rand();
    uint32_t kind = (uint32_t)(draw & 7u);
    uint32_t slot = (uint32_t)((draw >> 3u) & 15u);
    if (kind < 2u) {
        step_join_or_leave(slot, kind == 0u ? (draw >> 7u) % 3u : 2u);
        return;
    }
    if (kind < 5u) {
        step_mutate_and_refresh(slot, draw >> 7u);
        return;
    }
    if (kind == 5u) {
        viewerscreens_out out = {.bytes = model_unit, .cap = sizeof model_unit, .room = (uint32_t)((draw >> 7u) & 255u)};
        if (viewerscreens_next(&model_screens, slot, &out) == VIEWERSCREENS_UNIT) {
            apply_unit(&client_pages[slot], (core_str_t){out.bytes, out.len});
        }
        return;
    }
    viewerscreens_out out = {.bytes = model_unit, .cap = sizeof model_unit, .room = VIEWERSCREENS_UNIT_MAX};
    if (viewerscreens_next(&model_screens, slot, &out) == VIEWERSCREENS_UNIT) {
        apply_unit(&client_pages[slot], (core_str_t){out.bytes, out.len});
    }
}

static void test_random_100k_matches_whole_model(ctest_t *test) {
    viewerlook_setup setup = {
        .look = &viewerlook_answered_look,
        .surface_marks = MODEL_MARKS,
        .slot_count = VIEWERSCREENS_SLOTS_MAX,
        .surface_count = VIEWERLOOK_SURFACES
    };
    rng_state = UINT64_C(0xdeadbeefcafebabe);
    memset(&model_state, 0, sizeof model_state);
    memset(client_pages, 0, sizeof client_pages);
    viewerlook_init_arena(&ref_surface, &ref_arena);
    CHECK(test, viewerlook_init(&model_room, &model_screens, &setup));
    for (uint32_t slot = 0u; slot < VIEWERSCREENS_SLOTS_MAX; slot++) {
        viewerscreens_viewer viewer = {.person = slot + 1u, .layout = core_str_from_cstr(LAYOUT_NAMES[slot & 3u])};
        CHECK(test, viewerscreens_join(&model_screens, slot, &viewer));
    }
    for (uint32_t step = 1u; step <= MODEL_STEPS; step++) {
        run_random_step();
        if (step % MODEL_CHECK_EVERY == 0u) check_all_match_reference(test);
    }
    check_all_match_reference(test);
}

static void expect_one_full_at_1000(ctest_t *test, uint32_t slot, bool want_delete) {
    viewerscreens_out out = {.bytes = model_unit, .cap = sizeof model_unit, .room = VIEWERSCREENS_UNIT_MAX};
    core_str_t unit;
    bool has_delete;
    CHECK_EQ_I64(test, viewerscreens_next(&model_screens, slot, &out), VIEWERSCREENS_UNIT);
    unit = (core_str_t){out.bytes, out.len};
    has_delete = core_str_find(unit, core_str_from_cstr("\"deleteSurface\"")) != CORE_NPOS;
    CHECK(test, has_delete == want_delete);
    CHECK(test, core_str_find(unit, core_str_from_cstr("\"createSurface\"")) != CORE_NPOS);
    CHECK(test, core_str_find(unit, core_str_from_cstr("\"count\":1000")) != CORE_NPOS);
    out = (viewerscreens_out){.bytes = model_unit, .cap = sizeof model_unit, .room = VIEWERSCREENS_UNIT_MAX};
    CHECK_EQ_I64(test, viewerscreens_next(&model_screens, slot, &out), VIEWERSCREENS_NONE);
}

static void test_slow_viewer_1000_steps_gets_one_whole_page(ctest_t *test) {
    viewerlook_setup setup = {
        .look = &viewerlook_look,
        .surface_marks = MODEL_MARKS,
        .slot_count = 3u,
        .surface_count = 1u
    };
    viewerscreens_step step = {.state = &model_state, .bytes = sizeof model_state, .changed = MODEL_MARKS[0]};
    memset(&model_state, 0, sizeof model_state);
    memset(client_pages, 0, sizeof client_pages);
    CHECK(test, viewerlook_init(&model_room, &model_screens, &setup));
    for (uint32_t slot = 0u; slot < 3u; slot++) {
        viewerscreens_viewer viewer = {.person = slot + 1u, .layout = core_str_from_cstr("main")};
        CHECK(test, viewerscreens_join(&model_screens, slot, &viewer));
    }
    model_state.count = 1;
    viewerscreens_refresh_all(&model_screens, &step);
    drain_slot(test, 0u, 4u);
    drain_slot(test, 2u, 4u);
    for (int64_t turn = 2; turn <= MODEL_SLOW_STEPS; turn++) {
        model_state.count = turn;
        viewerscreens_refresh_all(&model_screens, &step);
        drain_slot(test, 0u, 4u);
    }
    expect_one_full_at_1000(test, 1u, false);
    expect_one_full_at_1000(test, 2u, true);
}

CTEST_SUITE("viewerscreens_model",
            {"random_100k_matches_whole_model", test_random_100k_matches_whole_model},
            {"slow_viewer_1000_steps_gets_one_whole_page", test_slow_viewer_1000_steps_gets_one_whole_page})
