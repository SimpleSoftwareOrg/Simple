#include <string.h>

#include "systems/outside/d1/d1_seen/src/d1_seen_glue.h"

static const int64_t us_per_s = 1000000;

static bool listing_starts(const outcall_go *event) {
    d1_arg_page page;
    d1_arg_changed changed;
    memcpy(&page, event->arg, sizeof page);
    memcpy(&changed, event->arg, sizeof changed);
    return event->operation == D1_OP_RESV_CHANGED ? changed.page == 0 : page.page == 0;
}

static uint8_t listing_of(d1_seen_rows *seen, const outcall_go *event) {
    d1_arg_changed changed;
    memcpy(&changed, event->arg, sizeof changed);
    if (event->operation == D1_OP_RESV_ALL) seen->whole_table = 0;
    if (event->operation != D1_OP_RESV_CHANGED) return d1_seen_family_of(event->operation);
    if (changed.page == 0) seen->whole_table = changed.from_ms == 0;
    return seen->whole_table != 0 ? D1_SEEN_BOOKING : D1_SEEN_NONE;
}

static bool full_due(int64_t full_at_us, int64_t now_us) {
    if (full_at_us <= 0 || now_us < full_at_us) return true;
    return now_us - full_at_us >= D1_SEEN_FULL_EVERY_S * us_per_s;
}

static bool swept(uint8_t family) { return family == D1_SEEN_EVENT || family == D1_SEEN_SERIES; }

void d1_seen_rows_on_go(d1_seen_rows *seen, const ev_head *head, const outcall_go *event) {
    uint8_t family = listing_of(seen, event);
    if (family == D1_SEEN_NONE) return;
    seen->page_opens[family] = listing_starts(event);
    if (seen->page_opens[family] != 0) {
        bool whole = seen->overflow != 0 && swept(family);
        seen->full[family] = whole || full_due(seen->full_at_us[family], head->time_us);
        if (whole) seen->overflow = 0;
    }
    seen->page_go[family] = head->seq;
}

static void list_all_again(d1_seen_rows *seen) {
    memset(seen->full_at_us, 0, sizeof seen->full_at_us);
}

static void note_readers(d1_seen_rows *seen, uint8_t family, uint8_t readers) {
    if (readers == seen->readers) return;
    seen->readers = readers;
    for (uint8_t other = D1_SEEN_EVENT; other < D1_SEEN_FAMILIES; other++) {
        bool whole = other == family && seen->page_opens[family] != 0 && seen->full[family] != 0;
        if (!whole) seen->full_at_us[other] = 0;
    }
}

static bool listing_ends(const d1_seen_rows *seen, uint8_t family, uint16_t rows) {
    bool empty = rows == 0 && seen->page_opens[family] != 0;
    return !empty && rows < (family == D1_SEEN_CONTENT ? D1_SEEN_CONTENT_PAGE : D1_SEEN_BOOKING_PAGE);
}

static void note_page(d1_seen_rows *seen, uint8_t family, const outcall_result *event, int64_t time_us) {
    d1_done_page done;
    d1_done_changed changed;
    bool walked = family == D1_SEEN_BOOKING && seen->whole_table != 0;
    memcpy(&done, event->done_arg, sizeof done);
    memcpy(&changed, event->done_arg, sizeof changed);
    if (walked) done.rows = changed.rows;
    else note_readers(seen, family, done.readers);
    if (swept(family) || seen->full[family] == 0) return;
    if (listing_ends(seen, family, done.rows)) seen->full_at_us[family] = time_us;
}

void d1_seen_rows_on_result(d1_seen_rows *seen, const ev_head *head, const outcall_result *event) {
    for (uint8_t family = D1_SEEN_EVENT; family < D1_SEEN_FAMILIES; family++) {
        if (seen->page_go[family] == 0 || seen->page_go[family] != event->go_seq) continue;
        seen->page_go[family] = 0;
        if (event->outcome == OUTCALL_OUTCOME_OK) note_page(seen, family, event, head->time_us);
        else if (seen->full[family] != 0) seen->full_at_us[family] = 0;
    }
}

void d1_seen_rows_on_run_wanted(d1_seen_rows *seen, const ev_head *head, const sync_run_wanted *event) {
    (void)head;
    if (event->adapter != SYNC_ADAPTER_D1) return;
    list_all_again(seen);
    if (seen->whole_table == 0) return;
    seen->whole_table = 0;
    seen->page_go[D1_SEEN_BOOKING] = 0;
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
    if (part->first) row->put_at_us = part->time_us;
    row->digest = d1_seen_mix(part->first ? d1_seen_start : row->digest, part->fixed, part->fixed_bytes);
    row->digest = d1_seen_mix(row->digest, part->tail.bytes, part->tail.len);
}

void d1_seen_drop_gap(d1_seen_rows *seen, uint8_t family, const calendar_drop_event_gap *gap, int64_t time_us) {
    drop_gap(seen, family, gap);
    if ((gap->bounds & CALENDAR_GAP_TO_HIGHEST) != 0 && seen->full[family] != 0) seen->full_at_us[family] = time_us;
}
