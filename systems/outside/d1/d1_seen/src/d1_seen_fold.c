#include <string.h>

#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

static const int64_t us_per_s = 1000000;

static bool listing_starts(uint16_t operation, const uint8_t arg[OUTCALL_ARG_BYTES]) {
    d1_arg_page page;
    d1_arg_changed changed;
    if (operation == D1_OP_RESV_CHANGED) {
        memcpy(&changed, arg, sizeof changed);
        return changed.page == 0;
    }
    memcpy(&page, arg, sizeof page);
    return page.page == 0;
}

static bool full_due(int64_t full_at_us, int64_t now_us) {
    if (full_at_us <= 0 || now_us < full_at_us) return true;
    return now_us - full_at_us >= D1_SEEN_FULL_EVERY_S * us_per_s;
}

void d1_seen_rows_on_go(d1_seen_rows *seen, const ev_head *head, const outcall_go *event) {
    uint8_t family = d1_seen_family_of(event->operation);
    if (family == D1_SEEN_NONE) return;
    if (listing_starts(event->operation, event->arg)) {
        seen->full[family] = seen->overflow != 0 || full_due(seen->full_at_us[family], head->time_us);
        if (seen->full[family] != 0) seen->full_at_us[family] = head->time_us;
    }
    seen->full_go[family] = seen->full[family] != 0 ? head->seq : 0;
}

void d1_seen_rows_on_result(d1_seen_rows *seen, const ev_head *head, const outcall_result *event) {
    (void)head;
    for (uint8_t family = D1_SEEN_EVENT; family < D1_SEEN_FAMILIES; family++) {
        if (seen->full_go[family] == 0 || seen->full_go[family] != event->go_seq) continue;
        if (event->outcome != OUTCALL_OUTCOME_OK) seen->full_at_us[family] = 0;
        seen->full_go[family] = 0;
    }
}

static bool place_of(const d1_seen_rows *seen, uint8_t family, const uint8_t *ident, uint32_t *place) {
    *place = d1_seen_above(seen, family, ident);
    if (*place == 0 || seen->rows[*place - 1u].family != family) return false;
    if (memcmp(seen->rows[*place - 1u].ident, ident, D1_ID_BYTES) != 0) return false;
    *place -= 1u;
    return true;
}

static d1_seen_row *row_for(d1_seen_rows *seen, uint8_t family, const uint8_t *ident) {
    uint32_t place;
    d1_seen_row *row;
    if (place_of(seen, family, ident, &place)) return &seen->rows[place];
    place = d1_seen_above(seen, family, ident);
    if (seen->count >= D1_SEEN_CAP) {
        seen->overflow = 1;
        return NULL;
    }
    memmove(&seen->rows[place + 1u], &seen->rows[place], (seen->count - place) * sizeof seen->rows[0]);
    row = &seen->rows[place];
    memset(row, 0, sizeof *row);
    memcpy(row->ident, ident, D1_ID_BYTES);
    row->family = family;
    seen->count++;
    return row;
}

static d1_seen_row *held(d1_seen_rows *seen, uint8_t family, const uint8_t *ident) {
    uint32_t place;
    return place_of(seen, family, ident, &place) ? &seen->rows[place] : NULL;
}

static void drop_rows(d1_seen_rows *seen, uint32_t from, uint32_t upto) {
    if (upto <= from || upto > seen->count) return;
    memmove(&seen->rows[from], &seen->rows[upto], (seen->count - upto) * sizeof seen->rows[0]);
    seen->count -= upto - from;
    memset(&seen->rows[seen->count], 0, (upto - from) * sizeof seen->rows[0]);
}

static void drop_gap(d1_seen_rows *seen, uint8_t family, const calendar_drop_event_gap *gap) {
    d1_seen_span span = {.family = family};
    uint32_t from;
    uint32_t upto;
    span.after = (gap->bounds & CALENDAR_GAP_FROM_LOWEST) != 0 ? NULL : gap->after;
    span.before = (gap->bounds & CALENDAR_GAP_TO_HIGHEST) != 0 ? NULL : gap->before;
    d1_seen_bounds(seen, &span, &from, &upto);
    if (upto - from > D1_SEEN_GONE_PER_GAP) upto = from + D1_SEEN_GONE_PER_GAP;
    drop_rows(seen, from, upto);
}

void d1_seen_note(d1_seen_rows *seen, const d1_seen_part *part) {
    d1_seen_row *row = part->first ? row_for(seen, part->family, part->ident) : held(seen, part->family, part->ident);
    if (row == NULL) return;
    row->digest = d1_seen_mix(part->first ? d1_seen_start : row->digest, part->fixed, part->fixed_bytes);
    row->digest = d1_seen_mix(row->digest, part->tail.bytes, part->tail.len);
}

void d1_seen_drop_gap(d1_seen_rows *seen, uint8_t family, const calendar_drop_event_gap *gap) {
    drop_gap(seen, family, gap);
}

void d1_seen_forget(d1_seen_rows *seen, uint8_t family, const uint8_t *ident) {
    uint32_t place;
    if (place_of(seen, family, ident, &place)) drop_rows(seen, place, place + 1u);
}
