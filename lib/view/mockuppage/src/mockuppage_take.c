#include <string.h>

#include "lib/view/mockuppage/src/mockuppage_internal.h"

static uint32_t take_digit(core_str_t text) {
    unsigned char digit;
    if (text.len != 1) return 0;
    digit = (unsigned char)text.ptr[0];
    if (digit < '1' || digit > '9') return 0;
    return (uint32_t)(digit - '0');
}

static mockuppage_told take_pair(mockuppage_state *state, const mockup_set *set, uint32_t variant) {
    uint32_t partner;
    if (!mockuppage_has_pair(state, set, variant)) return MOCKUPPAGE_REFUSED;
    partner = mockuppage_partner(set, variant);
    state->variant = variant < partner ? variant : partner;
    state->second = variant < partner ? partner : variant;
    state->width = 0;
    return MOCKUPPAGE_LOOKED;
}

static mockuppage_told take_only(mockuppage_state *state, const mockup_set *set, uint32_t variant) {
    if (variant == 0 || variant > set->variant_count || state->agreed != 0) return MOCKUPPAGE_REFUSED;
    state->variant = variant;
    state->second = 0;
    return MOCKUPPAGE_LOOKED;
}

static mockuppage_told take_width(mockuppage_state *state, core_str_t pixels) {
    static const char *const names[MOCKUPPAGE_WIDTHS] = {"0", "390", "820", "1440"};
    if (state->second != 0) return MOCKUPPAGE_REFUSED;
    for (size_t index = 0; index < MOCKUPPAGE_WIDTHS; index++) {
        if (!mockuppage_is(pixels, names[index])) continue;
        state->width = mockuppage_width_at(index)->pixels;
        return MOCKUPPAGE_LOOKED;
    }
    return MOCKUPPAGE_REFUSED;
}

static mockuppage_told take_look(mockuppage_state *state, const mockup_set *set, core_str_t view) {
    core_str_t verb;
    core_str_t rest;
    core_str_halve(view, mockuppage_str(" "), &verb, &rest);
    if (mockuppage_is(verb, "pair")) return take_pair(state, set, take_digit(rest));
    if (mockuppage_is(verb, "only")) return take_only(state, set, take_digit(rest));
    if (mockuppage_is(verb, "width")) return take_width(state, rest);
    if (mockuppage_is(view, "start")) {
        state->screen = set->start;
        return MOCKUPPAGE_MOVED;
    }
    if (!mockuppage_is(view, "mark") || state->agreed != 0) return MOCKUPPAGE_REFUSED;
    state->marking = !state->marking;
    return MOCKUPPAGE_LOOKED;
}

static mockuppage_told take_tap(mockuppage_state *state, const mockup_set *set, const mockuppage_press *press) {
    mockup_spot spot;
    uint32_t next;
    if (state->marking || mockup_screen(set, press->screen) != state->screen) return MOCKUPPAGE_NOTHING;
    if (!mockup_split(press->source, &spot) || !mockuppage_shows(state, spot.variant)) return MOCKUPPAGE_NOTHING;
    next = mockup_tap(set, state->screen, spot.part);
    if (next == MOCKUP_STAYS) {
        state->note = MOCKUPPAGE_NO_JUMP;
        return MOCKUPPAGE_STAYED;
    }
    state->screen = next;
    return MOCKUPPAGE_MOVED;
}

typedef struct layer_labels {
    const char *layer;
    const char *page;
    const char *line;
} layer_labels;

static bool take_layer(core_str_t source, mockup_spot *spot) {
    static const layer_labels labels[MOCKUP_VARIANTS_MAX] = {
        {"LookLayer1", "m1Page", "m1Line"}, {"LookLayer2", "m2Page", "m2Line"}, {"LookLayer3", "m3Page", "m3Line"}};
    for (uint32_t index = 0; index < MOCKUP_VARIANTS_MAX; index++) {
        const layer_labels *names = &labels[index];
        if (!mockuppage_is(source, names->layer) && !mockuppage_is(source, names->page) && !mockuppage_is(source, names->line)) continue;
        *spot = (mockup_spot){.variant = index + 1};
        return true;
    }
    return false;
}

static bool take_part_stands(const mockuppage_state *state, const mockuppage_eyes *eyes, const mockup_spot *spot) {
    const mockup_look look = {.set = eyes->set, .room = eyes->room, .variant = spot->variant, .screen = state->screen};
    return spot->part.len == 0 || mockup_parents(&look, spot->part, eyes->found);
}

static bool take_has_room(mockuppage_state *state) {
    if (state->count == MOCKUPPAGE_REMARKS_MAX) {
        state->note = MOCKUPPAGE_NO_ROOM;
        return false;
    }
    return state->next != UINT32_MAX;
}

static mockuppage_told take_place(mockuppage_state *state, const mockuppage_eyes *eyes, const mockuppage_press *press) {
    mockup_spot spot;
    if (!state->marking || mockup_screen(eyes->set, press->screen) != state->screen) return MOCKUPPAGE_NOTHING;
    if (!mockup_split(press->source, &spot) && !take_layer(press->source, &spot)) return MOCKUPPAGE_NOTHING;
    if (!mockuppage_shows(state, spot.variant) || !take_part_stands(state, eyes, &spot)) return MOCKUPPAGE_NOTHING;
    if (!take_has_room(state)) return MOCKUPPAGE_REFUSED;
    if (!mockuppage_set_spot(&state->field, spot.part)) return MOCKUPPAGE_NOTHING;
    state->field.place = press->place;
    state->field.variant = spot.variant;
    state->field.screen = state->screen;
    state->field.width = mockuppage_seen_width(state);
    state->writing = true;
    return MOCKUPPAGE_PLACED;
}

static mockuppage_told take_keep(mockuppage_state *state, const mockuppage_press *press) {
    mockuppage_remark *remark = &state->rows[state->count];
    if (!state->writing || press->number != state->next) return MOCKUPPAGE_NOTHING;
    if (state->count == MOCKUPPAGE_REMARKS_MAX || state->next == UINT32_MAX) return MOCKUPPAGE_NOTHING;
    if (!mockuppage_is_text(press->text)) {
        state->note = MOCKUPPAGE_NO_WORDS;
        return MOCKUPPAGE_REFUSED;
    }
    memset(remark, 0, sizeof *remark);
    memcpy(remark->text, press->text.ptr, press->text.len);
    memcpy(&remark->spot, &state->field, sizeof remark->spot);
    remark->number = state->next;
    state->count++;
    state->next++;
    memset(&state->field, 0, sizeof state->field);
    state->writing = false;
    return MOCKUPPAGE_KEPT;
}

static mockuppage_told take_leave(mockuppage_state *state) {
    if (!state->writing) return MOCKUPPAGE_NOTHING;
    memset(&state->field, 0, sizeof state->field);
    state->writing = false;
    return MOCKUPPAGE_LEFT;
}

static mockuppage_told take_drop(mockuppage_state *state, uint32_t number) {
    for (uint32_t index = 0; index < state->count; index++) {
        if (state->rows[index].number != number || state->rows[index].fate != MOCKUPPAGE_NEW) continue;
        state->count--;
        memmove(&state->rows[index], &state->rows[index + 1], (state->count - index) * sizeof *state->rows);
        memset(&state->rows[state->count], 0, sizeof *state->rows);
        return MOCKUPPAGE_DROPPED;
    }
    return MOCKUPPAGE_NOTHING;
}

mockuppage_told mockuppage_take(mockuppage_state *state, const mockuppage_eyes *eyes, const mockuppage_press *press) {
    if (press->kind == MOCKUPPAGE_NO_PRESS || state->variant == 0) return MOCKUPPAGE_NOTHING;
    state->note = MOCKUPPAGE_QUIET;
    if (press->kind == MOCKUPPAGE_PRESS_LOOK) return take_look(state, eyes->set, press->view);
    if (press->kind == MOCKUPPAGE_PRESS_TAP) return take_tap(state, eyes->set, press);
    if (state->agreed != 0) return MOCKUPPAGE_NOTHING;
    if (press->kind == MOCKUPPAGE_PRESS_PLACE) return take_place(state, eyes, press);
    if (press->kind == MOCKUPPAGE_PRESS_KEEP) return take_keep(state, press);
    if (press->kind == MOCKUPPAGE_PRESS_LEAVE) return take_leave(state);
    return take_drop(state, press->number);
}
