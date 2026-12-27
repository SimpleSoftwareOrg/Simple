#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "apps/factory/starter/starter_rules.h"

static bool code_ran(starter_end end) {
    return end == STARTER_CRASH || end == STARTER_LATE || end == STARTER_UNSEEN;
}

void starter_rest(starter_note *note) {
    note->stage = STARTER_IDLE;
    note->process = 0;
    note->why = STARTER_WHY_NOT;
    note->ends_ms = 0;
}

starter_next starter_judge(starter_note *note, starter_end end) {
    starter_rest(note);
    if (end == STARTER_CLEAN) return STARTER_FINISH;
    if (end == STARTER_UNSEEN) {
        note->cuts++;
        if (note->cuts < STARTER_CUTS_MOST) return STARTER_AGAIN;
    }
    note->cuts = 0;
    if (code_ran(end) && note->attached.count > 0 && note->leaves < STARTER_LEAVES_MOST) {
        note->leaves++;
        return STARTER_LEAVE_SYSTEMS;
    }
    if (note->proven && end != STARTER_NOT_WHOLE) return STARTER_AGAIN;
    return note->backs < STARTER_BACKS_MOST ? STARTER_GO_BACK : STARTER_STOP;
}

const starter_part *starter_part_find(const starter_parts *parts, core_str_t name) {
    for (uint32_t index = 0; index < parts->count; index++) {
        if (core_str_eq(core_str_from_cstr(parts->rows[index].name), name)) return &parts->rows[index];
    }
    return NULL;
}

void starter_part_drop(starter_parts *parts, core_str_t name) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < parts->count; index++) {
        if (core_str_eq(core_str_from_cstr(parts->rows[index].name), name)) continue;
        parts->rows[kept] = parts->rows[index];
        kept++;
    }
    parts->count = kept;
}

bool starter_part_put(starter_parts *parts, core_str_t name, const verbook_digest *digest) {
    starter_part fresh = {.digest = *digest};
    if (!starter_name_fits(name)) return false;
    memcpy(fresh.name, name.ptr, name.len);
    starter_part_drop(parts, core_str_from_cstr(fresh.name));
    if (parts->count == STARTER_SYSTEMS) return false;
    parts->rows[parts->count] = fresh;
    parts->count++;
    return true;
}
