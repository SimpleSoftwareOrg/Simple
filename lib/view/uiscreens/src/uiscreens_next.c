#include <string.h>

#include "lib/view/uiscreens/uiscreens.h"

typedef enum uiscreens_want { UISCREENS_WANT_NOTHING = 0, UISCREENS_WANT_SKIP, UISCREENS_WANT_DELETE, UISCREENS_WANT_PRESENT } uiscreens_want;

typedef struct uiscreens_pick {
    uiscreens *screens;
    uiscreens_open *open;
    core_buf_t *unit;
    uint32_t index;
} uiscreens_pick;

static const char VERSION[] = "1.0";

static core_str_t version_text(void) {
    return (core_str_t){VERSION, sizeof VERSION - 1u};
}

static core_str_t held_id(const uiscreens_pick *pick) {
    return (core_str_t){pick->open->ids[pick->index], pick->open->lens[pick->index]};
}

static uiscreens_rc skip_surface(const uiscreens_pick *pick) {
    pick->open->skipped |= 1u << pick->index;
    if (pick->open->skip_count < UISCREENS_SKIP_MOST) pick->open->skip_count++;
    return UISCREENS_NONE;
}

static uiscreens_want want_of(const uiscreens_pick *pick) {
    uint32_t bit = 1u << pick->index;
    const uiscreens *screens = pick->screens;
    uint64_t held = pick->open->gens[pick->index];
    if ((pick->open->skipped & bit) != 0u) return UISCREENS_WANT_NOTHING;
    if ((screens->broken & bit) != 0u) return UISCREENS_WANT_SKIP;
    if ((screens->present & bit) == 0u) return held == 0u ? UISCREENS_WANT_NOTHING : UISCREENS_WANT_DELETE;
    if (screens->now[pick->index].surface_id.len > UISCREENS_ID_MAX) return UISCREENS_WANT_SKIP;
    return held == screens->gen ? UISCREENS_WANT_NOTHING : UISCREENS_WANT_PRESENT;
}

static bool put_delete(const uiscreens_pick *pick) {
    return a2ui_encode_delete_surface(pick->unit, version_text(), held_id(pick)) == A2UI_OUT_OK;
}

static bool put_present(const uiscreens_pick *pick) {
    const uiscreens *screens = pick->screens;
    const a2ui_view_surface_t *now = &screens->now[pick->index];
    uint64_t held = pick->open->gens[pick->index];
    if (held + 1u == screens->gen && core_str_eq(held_id(pick), now->surface_id)) {
        return a2ui_view_emit_diff(&screens->prev[pick->index], now, screens->config.scratch, pick->unit) == A2UI_VIEW_OK;
    }
    if (held != 0u && !put_delete(pick)) return false;
    return a2ui_view_emit_full(now, screens->config.scratch, pick->unit) == A2UI_VIEW_OK;
}

static void commit(const uiscreens_pick *pick, bool present) {
    const a2ui_view_surface_t *now = &pick->screens->now[pick->index];
    if (!present) {
        pick->open->gens[pick->index] = 0u;
        pick->open->lens[pick->index] = 0u;
        return;
    }
    pick->open->gens[pick->index] = pick->screens->gen;
    pick->open->lens[pick->index] = now->surface_id.len;
    memcpy(pick->open->ids[pick->index], now->surface_id.ptr, now->surface_id.len);
}

static uiscreens_rc surface_unit(const uiscreens_pick *pick, uiscreens_out *out) {
    uiscreens_want want = want_of(pick);
    bool built;
    size_t len;
    if (want == UISCREENS_WANT_NOTHING) return UISCREENS_NONE;
    if (want == UISCREENS_WANT_SKIP) return skip_surface(pick);
    built = want == UISCREENS_WANT_DELETE ? put_delete(pick) : put_present(pick);
    len = core_buf_len(pick->unit);
    if (!built || core_buf_overflow(pick->unit)) return skip_surface(pick);
    if (len > out->room) return UISCREENS_ROOM;
    commit(pick, want == UISCREENS_WANT_PRESENT);
    out->len = len & UINT32_MAX;
    return len == 0u ? UISCREENS_NONE : UISCREENS_UNIT;
}

static bool next_sound(const uiscreens *screens, uint32_t slot, const uiscreens_out *out) {
    if (screens == NULL || out == NULL || out->bytes == NULL || out->cap == 0u) return false;
    return slot < UISCREENS_SLOTS && screens->gen != 0u;
}

static uiscreens_rc answer_unit(uiscreens_answer *answer, uiscreens_out *out) {
    core_buf_t unit;
    size_t len;
    if (!answer->waiting) return UISCREENS_NONE;
    (void)core_buf_init(&unit, out->bytes, out->cap);
    if (a2ui_encode_answered(&unit, &answer->press) != A2UI_OUT_OK) return UISCREENS_ROOM;
    len = core_buf_len(&unit);
    if (len > out->room) return UISCREENS_ROOM;
    answer->waiting = false;
    out->len = len & UINT32_MAX;
    return UISCREENS_UNIT;
}

uiscreens_rc uiscreens_next(uiscreens *screens, uint32_t slot, uiscreens_out *out) {
    core_buf_t unit;
    uiscreens_pick pick = {.screens = screens, .unit = &unit};
    uiscreens_rc said;
    if (out != NULL) out->len = 0u;
    if (!next_sound(screens, slot, out)) return UISCREENS_NONE;
    pick.open = &screens->open[slot];
    for (uint32_t index = 0; index < screens->config.surface_count; index++) {
        pick.index = index;
        (void)core_buf_init(&unit, out->bytes, out->cap);
        said = surface_unit(&pick, out);
        if (said != UISCREENS_NONE) return said;
    }
    return answer_unit(&screens->answers[slot], out);
}
