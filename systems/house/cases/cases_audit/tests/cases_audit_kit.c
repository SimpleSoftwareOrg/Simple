#include "systems/house/cases/cases_audit/tests/cases_audit_kit.h"

#include <string.h>

enum { ROOM = 64 };

bool audit_kit_fold(cases_audit_book *state, const ev_head *head, const void *payload) {
    _Alignas(8) unsigned char copy[ROOM] = {0};
    const ev_selector *selector = &cases_audit_module.selectors[0];
    if (head->len > sizeof copy) return false;
    memcpy(copy, payload, head->len);
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind != head->kind || head->len < fold->least) continue;
        fold->fold(state, head, copy);
        return true;
    }
    return false;
}

bool audit_kit_seen(cases_audit_book *state, int64_t time_us, const cases_viewed *event) {
    ev_head head = {.len = sizeof *event, .kind = CASES_VIEWED, .seq = 1, .time_us = time_us};
    return audit_kit_fold(state, &head, event);
}

static bool ring_sound(const cases_audit_book *state, bool refused) {
    uint32_t held = cases_audit_held(state, refused);
    for (uint32_t back = 0; back < held; back++) {
        const cases_audit_row *row = cases_audit_newest(state, refused, back);
        if (row == NULL || row->calls == 0u || (row->outcome == CASES_SEEN_ALLOWED) == refused) return false;
        if (!refused && (row->rest != CASES_AUDIT_SINGLE || row->calls != 1u)) return false;
    }
    return cases_audit_newest(state, refused, held) == NULL;
}

bool audit_kit_sound(const cases_audit_book *state) {
    return ring_sound(state, false) && ring_sound(state, true);
}
