#include "lib/view/screendiff/src/screendiff_internal.h"

static const json_value_t *stand_part(const diff_side *side, uint32_t index) {
    uint32_t own = core_at_most_u32(json_len(side->list), UINT32_MAX);
    return index < own ? json_at(side->list, index) : json_at(side->base, index - own);
}

static uint32_t stand_spot(const diff_side *side, core_str_t name) {
    uint32_t index = 0;
    while (index < side->count && !core_str_eq(side->names[index], name)) index++;
    return index;
}

static void stand_put(diff_side *side, core_str_t name) {
    uint32_t spot = stand_spot(side, name);
    if (spot == side->count || side->stands[spot]) return;
    side->stands[spot] = true;
    side->open[side->open_count] = spot;
    side->open_count++;
}

static void stand_walk(diff_side *side) {
    core_str_t name = {0};
    for (uint32_t index = 0; index < side->count; index++) {
        side->names[index] = diff_text(stand_part(side, index), "id");
        side->stands[index] = false;
    }
    stand_put(side, core_str_from_cstr("root"));
    for (uint32_t next = 0; next < side->open_count; next++) {
        const json_value_t *part = stand_part(side, side->open[next]);
        for (size_t index = 0; diff_child(part, index, &name); index++) stand_put(side, name);
    }
}

static bool stand_side(diff_work *work, diff_side *side) {
    side->count = core_at_most_u32(json_len(side->list) + json_len(side->base), UINT32_MAX);
    side->names = diff_take(work, (side->count + 1) * sizeof *side->names, _Alignof(core_str_t));
    side->stands = diff_take(work, side->count + 1, _Alignof(bool));
    side->open = diff_take(work, (side->count + 1) * sizeof *side->open, _Alignof(uint32_t));
    if (side->names == NULL || side->stands == NULL || side->open == NULL) return false;
    stand_walk(side);
    return true;
}

bool diff_stands_read(diff_work *work, const diff_deed_place *place, diff_stands *stands) {
    *stands = (diff_stands){.before = {.list = place->list.before, .base = place->base.before},
                            .after = {.list = place->list.after, .base = place->base.after}};
    return stand_side(work, &stands->before) && stand_side(work, &stands->after);
}

diff_stand diff_stand_of(const diff_stands *stands, core_str_t name) {
    uint32_t before = stand_spot(&stands->before, name);
    uint32_t after = stand_spot(&stands->after, name);
    if (before == stands->before.count || after == stands->after.count) return DIFF_ALONE;
    if (stands->before.stands[before]) return stands->after.stands[after] ? DIFF_STAYS : DIFF_LEFT;
    return stands->after.stands[after] ? DIFF_CAME : DIFF_NOWHERE;
}
