#include <string.h>

#include "lib/view/viewerscreens/src/viewerscreens_internal.h"

typedef enum viewerscreens_want {
    VIEWERSCREENS_WANT_NOTHING = 0,
    VIEWERSCREENS_WANT_SKIP,
    VIEWERSCREENS_WANT_DELETE,
    VIEWERSCREENS_WANT_PRESENT
} viewerscreens_want;

typedef struct viewerscreens_pick {
    viewerscreens *screens;
    viewerscreens_slot *slot_ptr;
    core_buf_t *unit;
    uint32_t slot;
    uint32_t index;
} viewerscreens_pick;

static const char VERSION[] = "1.0";

static core_str_t version_text(void) {
    return (core_str_t){VERSION, sizeof VERSION - 1u};
}

static core_str_t held_id(const viewerscreens_pick *pick) {
    const viewerscreens_open *open = &pick->slot_ptr->open;
    return (core_str_t){open->ids[pick->index], open->lens[pick->index]};
}

static viewerscreens_rc skip_surface(const viewerscreens_pick *pick) {
    viewerscreens_open *open = &pick->slot_ptr->open;
    open->skipped |= 1u << pick->index;
    if (open->skip_count < VIEWERSCREENS_SKIP_MOST) open->skip_count++;
    return VIEWERSCREENS_NONE;
}

static viewerscreens_want want_of(const viewerscreens_pick *pick) {
    uint32_t bit = 1u << pick->index;
    const viewerscreens_slot *slot_ptr = pick->slot_ptr;
    uint64_t held = slot_ptr->open.gens[pick->index];
    const a2ui_view_surface_t *now = viewerscreens_surface_at(pick->screens, pick->slot, pick->index, true);
    if ((slot_ptr->open.skipped & bit) != 0u) return VIEWERSCREENS_WANT_NOTHING;
    if ((slot_ptr->broken & bit) != 0u) return VIEWERSCREENS_WANT_SKIP;
    if ((slot_ptr->present & bit) == 0u) return held == 0u ? VIEWERSCREENS_WANT_NOTHING : VIEWERSCREENS_WANT_DELETE;
    if (now->surface_id.len > VIEWERSCREENS_ID_MAX) return VIEWERSCREENS_WANT_SKIP;
    return held == slot_ptr->now_gen[pick->index] ? VIEWERSCREENS_WANT_NOTHING : VIEWERSCREENS_WANT_PRESENT;
}

static bool put_delete(const viewerscreens_pick *pick) {
    return a2ui_encode_delete_surface(pick->unit, version_text(), held_id(pick)) == A2UI_OUT_OK;
}

static bool put_present(const viewerscreens_pick *pick) {
    const a2ui_view_surface_t *now = viewerscreens_surface_at(pick->screens, pick->slot, pick->index, true);
    const a2ui_view_surface_t *prev = viewerscreens_surface_at(pick->screens, pick->slot, pick->index, false);
    uint64_t held = pick->slot_ptr->open.gens[pick->index];
    a2ui_view_scratch_t *scratch = pick->screens->config.scratch;
    if (held != 0u && held == pick->slot_ptr->prev_gen[pick->index] && core_str_eq(held_id(pick), now->surface_id)) {
        return a2ui_view_emit_diff(prev, now, scratch, pick->unit) == A2UI_VIEW_OK;
    }
    if (held != 0u && !put_delete(pick)) return false;
    return a2ui_view_emit_full(now, scratch, pick->unit) == A2UI_VIEW_OK;
}

static void commit(const viewerscreens_pick *pick, bool present) {
    viewerscreens_open *open = &pick->slot_ptr->open;
    const a2ui_view_surface_t *now = viewerscreens_surface_at(pick->screens, pick->slot, pick->index, true);
    if (!present) {
        open->gens[pick->index] = 0u;
        open->lens[pick->index] = 0u;
        return;
    }
    open->gens[pick->index] = pick->slot_ptr->now_gen[pick->index];
    open->lens[pick->index] = now->surface_id.len;
    memcpy(open->ids[pick->index], now->surface_id.ptr, now->surface_id.len);
}

static viewerscreens_rc surface_unit(const viewerscreens_pick *pick, viewerscreens_out *out) {
    viewerscreens_want want = want_of(pick);
    bool built;
    size_t len;
    if (want == VIEWERSCREENS_WANT_NOTHING) return VIEWERSCREENS_NONE;
    if (want == VIEWERSCREENS_WANT_SKIP) return skip_surface(pick);
    built = want == VIEWERSCREENS_WANT_DELETE ? put_delete(pick) : put_present(pick);
    len = core_buf_len(pick->unit);
    if (!built || core_buf_overflow(pick->unit) || len > VIEWERSCREENS_UNIT_MAX) return skip_surface(pick);
    if (len > out->room) return VIEWERSCREENS_ROOM;
    commit(pick, want == VIEWERSCREENS_WANT_PRESENT);
    out->len = len & UINT32_MAX;
    return len == 0u ? VIEWERSCREENS_NONE : VIEWERSCREENS_UNIT;
}

static bool next_sound(const viewerscreens *screens, uint32_t slot, const viewerscreens_out *out) {
    if (screens == NULL || out == NULL || out->bytes == NULL || out->cap == 0u) return false;
    return slot < screens->config.slot_count && screens->config.slots[slot].active;
}

static viewerscreens_rc answer_unit(viewerscreens_answer *answer, viewerscreens_out *out) {
    core_buf_t unit;
    size_t len;
    if (!answer->waiting) return VIEWERSCREENS_NONE;
    (void)core_buf_init(&unit, out->bytes, out->cap);
    if (a2ui_encode_answered(&unit, &answer->press) != A2UI_OUT_OK) return VIEWERSCREENS_ROOM;
    len = core_buf_len(&unit);
    if (len > out->room) return VIEWERSCREENS_ROOM;
    answer->waiting = false;
    out->len = len & UINT32_MAX;
    return VIEWERSCREENS_UNIT;
}

viewerscreens_rc viewerscreens_next(viewerscreens *screens, uint32_t slot, viewerscreens_out *out) {
    core_buf_t unit;
    viewerscreens_pick pick = {.screens = screens, .unit = &unit, .slot = slot};
    viewerscreens_rc said;
    if (out != NULL) out->len = 0u;
    if (!next_sound(screens, slot, out)) return VIEWERSCREENS_NONE;
    pick.slot_ptr = &screens->config.slots[slot];
    for (uint32_t index = 0u; index < screens->config.surface_count; index++) {
        pick.index = index;
        (void)core_buf_init(&unit, out->bytes, out->cap);
        said = surface_unit(&pick, out);
        if (said != VIEWERSCREENS_NONE) return said;
    }
    return answer_unit(&pick.slot_ptr->answer, out);
}
