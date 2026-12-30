#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "lib/view/viewerscreens/tests/viewerlook.h"

static const char CATALOG[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";
static const char LONG_ID[] = "abcdefghijklmnopqrstuvwxyz0123456";
static const char MAX_ID[] = "abcdefghijklmnopqrstuvwxyz012345";
static const char LETTERS[] = "abcdefghijklmnopqrstuvwxyz";

static uint32_t total_calls;
static uint32_t answered_calls;
static uint32_t per_slot_calls[VIEWERSCREENS_SLOTS_MAX];

static core_str_t text_of(const char *text) {
    return core_str_from_cstr(text);
}

void viewerlook_reset_calls(void) {
    total_calls = 0u;
    answered_calls = 0u;
    memset(per_slot_calls, 0, sizeof per_slot_calls);
}

uint32_t viewerlook_calls(void) {
    return total_calls;
}

uint32_t viewerlook_slot_calls(uint32_t slot) {
    return slot < VIEWERSCREENS_SLOTS_MAX ? per_slot_calls[slot] : 0u;
}

uint32_t viewerlook_answered_calls(void) {
    return answered_calls;
}

static uint64_t marks_for_layout(core_str_t layout) {
    if (core_str_eq(layout, text_of("high"))) return VIEWERLOOK_MARK_HIGH;
    if (core_str_eq(layout, text_of("static"))) return 0u;
    if (core_str_eq(layout, text_of("panel"))) return VIEWERLOOK_MARK_PANEL;
    return VIEWERLOOK_MARK_MAIN;
}

static a2ui_view_rc_t draw_main_comps(const viewerlook_state *state, viewerscreens_draw *draw) {
    core_str_t children[VIEWERLOOK_CHILDREN] = {text_of("count_text"), text_of("person_text")};
    a2ui_view_surface_t *out = draw->out;
    a2ui_view_rc_t step_rc = a2ui_view_set_meta(out, text_of("1.0"), text_of("main"), text_of(CATALOG));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_begin_component(out, text_of("root"), text_of("Column"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_children(out, draw->scratch, children, VIEWERLOOK_CHILDREN);
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_begin_component(out, text_of("count_text"), text_of("Text"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_str(out, draw->scratch, text_of("text"), text_of("Count"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_begin_component(out, text_of("person_text"), text_of("Text"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_str(out, draw->scratch, text_of("text"), draw->viewer->layout);
    if (step_rc == A2UI_VIEW_OK && state->extra != 0u) {
        step_rc = a2ui_view_begin_component(out, text_of("extra_note"), text_of("Text"));
        if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_str(out, draw->scratch, text_of("text"), text_of("Extra"));
    }
    return step_rc;
}

static a2ui_view_rc_t draw_person_data(const viewerscreens_draw *draw) {
    char num_room[32];
    core_buf_t num_buf;
    CORE_BUF_START(&num_buf, num_room);
    core_buf_put_u64(&num_buf, draw->viewer->person);
    return a2ui_view_set_data_json(draw->out, draw->scratch, text_of("/person"), core_buf_str(&num_buf));
}

static a2ui_view_rc_t draw_main_data(const viewerlook_state *state, viewerscreens_draw *draw) {
    a2ui_view_rc_t step_rc = a2ui_view_set_data_i64(draw->out, draw->scratch, text_of("/count"), state->count);
    if (step_rc == A2UI_VIEW_OK) step_rc = draw_person_data(draw);
    if (step_rc == A2UI_VIEW_OK && state->secret.len > 0u && draw->viewer->person == state->secret_person) {
        step_rc = a2ui_view_set_data_json(draw->out, draw->scratch, text_of("/secret"), state->secret);
    }
    if (step_rc == A2UI_VIEW_OK && state->pad.len > 0u) {
        step_rc = a2ui_view_set_data_json(draw->out, draw->scratch, text_of("/pad"), state->pad);
    }
    if (step_rc == A2UI_VIEW_OK && state->pad.len > 0u && state->twice != 0u) {
        step_rc = a2ui_view_set_data_json(draw->out, draw->scratch, text_of("/more"), state->pad);
    }
    return step_rc;
}

static a2ui_view_rc_t draw_second(const viewerlook_state *state, viewerscreens_draw *draw) {
    const char *name = state->long_id == 1u ? LONG_ID : (state->long_id == 2u ? MAX_ID : "second");
    a2ui_view_rc_t step_rc;
    if (state->second == 0u) return A2UI_VIEW_OK;
    step_rc = a2ui_view_set_meta(draw->out, text_of("1.0"), text_of(name), text_of(CATALOG));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_begin_component(draw->out, text_of("root"), text_of("Text"));
    if (step_rc == A2UI_VIEW_OK) step_rc = a2ui_view_prop_str(draw->out, draw->scratch, text_of("text"), text_of("Second"));
    if (step_rc == A2UI_VIEW_OK) {
        step_rc = a2ui_view_set_data_i64(draw->out, draw->scratch, text_of("/second"), state->second_count);
    }
    return step_rc;
}

static a2ui_view_rc_t draw_main(const viewerlook_state *state, viewerscreens_draw *draw) {
    a2ui_view_rc_t step_rc;
    if (state->dynamic_marks != 0u) draw->marks = marks_for_layout(draw->viewer->layout);
    if (state->hide_zero != 0u) return A2UI_VIEW_OK;
    step_rc = draw_main_comps(state, draw);
    if (step_rc == A2UI_VIEW_OK) step_rc = draw_main_data(state, draw);
    return step_rc;
}

a2ui_view_rc_t viewerlook_draw(const viewerlook_state *state, viewerscreens_draw *draw) {
    if (draw == NULL || draw->out == NULL || draw->viewer == NULL) return A2UI_VIEW_BAD_ARG;
    total_calls++;
    if (draw->slot < VIEWERSCREENS_SLOTS_MAX) per_slot_calls[draw->slot]++;
    if (state == NULL || state->broken != 0u) return A2UI_VIEW_BAD_ARG;
    return draw->surface == 0u ? draw_main(state, draw) : draw_second(state, draw);
}

static a2ui_view_rc_t look_render(viewerscreens_draw *draw) {
    const viewerlook_state *state;
    if (draw == NULL) return A2UI_VIEW_BAD_ARG;
    if (draw->state == NULL || draw->bytes < sizeof *state) return viewerlook_draw(NULL, draw);
    state = draw->state;
    return viewerlook_draw(state, draw);
}

static bool look_answered(const void *raw, uint32_t slot, const viewerscreens_viewer *viewer, a2ui_press_t *press) {
    const viewerlook_state *state = raw;
    answered_calls++;
    if (state == NULL || viewer == NULL || press == NULL || slot >= VIEWERSCREENS_SLOTS_MAX) return false;
    if (!state->named[slot] || state->named_person[slot] != viewer->person) return false;
    *press = state->press[slot];
    return true;
}

const viewerscreens_look viewerlook_look = {.render = look_render};
const viewerscreens_look viewerlook_answered_look = {.render = look_render, .answered = look_answered};

void viewerlook_init_arena(a2ui_view_surface_t *surface, viewerlook_arena *arena) {
    a2ui_view_caps_t caps = {VIEWERLOOK_COMPS, VIEWERLOOK_PROPS, VIEWERLOOK_DATA, VIEWERLOOK_TEXT};
    a2ui_view_mem_t mem = {arena->comps, arena->props, arena->data, arena->text};
    testfit_sure(a2ui_view_init(surface, &caps, &mem) == A2UI_VIEW_OK);
}

bool viewerlook_init(viewerlook_room *room, viewerscreens *screens, const viewerlook_setup *setup) {
    viewerscreens_config config;
    uint32_t total;
    if (room == NULL || setup == NULL) return false;
    if (setup->slot_count > VIEWERSCREENS_SLOTS_MAX || setup->surface_count > VIEWERLOOK_SURFACES) return false;
    total = setup->slot_count * setup->surface_count;
    for (uint32_t index = 0u; index < total; index++) {
        viewerlook_init_arena(&room->held[index], &room->held_arenas[index]);
        viewerlook_init_arena(&room->next[index], &room->next_arenas[index]);
    }
    config = (viewerscreens_config){.look = setup->look, .slots = room->slots, .held = room->held,
                                    .next = room->next, .scratch = &room->scratch,
                                    .surface_marks = setup->surface_marks, .slot_count = setup->slot_count,
                                    .surface_count = setup->surface_count};
    return viewerscreens_init(screens, &config);
}

core_str_t viewerlook_pad(char *room, uint32_t pad, int64_t count) {
    int64_t letter = count % VIEWERLOOK_LETTERS;
    if (room == NULL || pad == 0u || pad > VIEWERLOOK_PAD_MAX) return (core_str_t){NULL, 0u};
    if (letter < 0) letter += VIEWERLOOK_LETTERS;
    room[0] = '"';
    memset(room + 1, LETTERS[letter], pad);
    room[pad + 1u] = '"';
    return (core_str_t){room, pad + 2u};
}

bool viewerlook_has_bytes(const void *hay, size_t hay_len, const char *needle) {
    const unsigned char *bytes = hay;
    size_t needle_len = strlen(needle);
    if (needle_len == 0u || hay_len < needle_len) return false;
    for (size_t place = 0u; place <= hay_len - needle_len; place++) {
        if (memcmp(bytes + place, needle, needle_len) == 0) return true;
    }
    return false;
}

bool viewerlook_all_zero(const void *bytes, size_t len) {
    const unsigned char *place = bytes;
    for (size_t index = 0u; index < len; index++) {
        if (place[index] != 0u) return false;
    }
    return true;
}

bool viewerlook_arena_clean(const viewerlook_arena *arena) {
    return viewerlook_all_zero(arena->comps, sizeof arena->comps) &&
           viewerlook_all_zero(arena->props, sizeof arena->props) &&
           viewerlook_all_zero(arena->data, sizeof arena->data) &&
           viewerlook_all_zero(arena->text, sizeof arena->text);
}

static bool no_text(core_str_t text) {
    return text.ptr == NULL && text.len == 0u;
}

bool viewerlook_surface_clean(const a2ui_view_surface_t *surface) {
    if (!no_text(surface->version) || !no_text(surface->surface_id) || !no_text(surface->catalog_id)) return false;
    if (surface->comp_count != 0u || surface->prop_count != 0u || surface->data_count != 0u) return false;
    return surface->text_used == 0u && surface->active_comp == 0u && !surface->has_active_comp;
}
