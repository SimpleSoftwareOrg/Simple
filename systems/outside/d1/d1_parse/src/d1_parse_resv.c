#include <string.h>

#include "systems/outside/d1/d1_parse/src/d1_parse_rules.h"

enum { MS_PER_S = 1000 };

static const uint32_t resv_optional = 1u << D1_PARSE_COL_CANCELLED | 1u << D1_PARSE_COL_KEY;

static bool resv_valid(const d1_parse_walker *walker) {
    const d1_parse_row *row = &walker->row;
    uint32_t need = walker->columns & ~resv_optional;
    if ((row->seen & walker->columns) != walker->columns || (row->good & need) != need || (row->bad & need) != 0) {
        return false;
    }
    return row->status != RESERVATIONS_STATUS_CANCELLED || d1_parse_column_ok(walker, D1_PARSE_COL_CANCELLED);
}

static uint32_t pack_texts(d1_parse_walker *walker, reservations_core *core) {
    uint16_t *lengths[D1_PARSE_TEXT_FIELDS] = {&core->name_bytes, &core->phone_bytes, &core->email_bytes,
                                               &core->notes_bytes, &core->reason_bytes};
    uint32_t used = 0;
    for (size_t field = 0; field < D1_PARSE_TEXT_FIELDS; field++) {
        core_str_t text = d1_parse_row_text(&walker->row, field);
        *lengths[field] = (uint16_t)text.len;
        if (text.len > 0) core->texts = (uint8_t)(core->texts | 1u << field);
        if (text.len > 0) memcpy(walker->packed + used, text.ptr, text.len);
        used += (uint32_t)text.len;
    }
    return used;
}

static void core_of(const d1_parse_row *row, reservations_core *core) {
    int64_t created = row->created_ms / MS_PER_S, updated = row->updated_ms / MS_PER_S;
    memset(core, 0, sizeof *core);
    memcpy(core->reservation, row->ident, D1_ID_BYTES);
    memcpy(core->event, row->event, D1_ID_BYTES);
    memcpy(core->table, row->table, RESERVATIONS_TABLE_BYTES);
    core->created_utc = created;
    core->updated_utc = updated > created ? updated : created;
    core->arrival_min = row->arrival_min;
    core->party = row->party;
    core->status = row->status;
    memcpy(core->lang, row->lang, sizeof core->lang);
}

static int64_t cancelled_at(const d1_parse_row *row) {
    return row->status == RESERVATIONS_STATUS_CANCELLED && row->cancelled_set ? row->cancelled_ms / MS_PER_S : 0;
}

static bool put_resv(d1_parse_walker *walker, const d1_seen_resv *put) {
    core_str_t texts = {(const char *)walker->packed, put->texts.len};
    reservations_cancelled cancelled = {.cancelled_utc = put->cancelled_utc};
    if (!d1_parse_issue(walker, D1_PARSE_PUT_RESV, put->core, texts)) return false;
    if (cancelled.cancelled_utc == 0) return true;
    memcpy(cancelled.reservation, walker->row.ident, D1_ID_BYTES);
    return d1_parse_issue(walker, D1_PARSE_PUT_CANCELLED, &cancelled, (core_str_t){NULL, 0});
}

static bool left_out(const d1_parse_walker *walker, const d1_seen_resv *put) {
    const d1_seen_view *seen = &walker->slice.seen;
    if (walker->operation == D1_OP_RESV_ALL) return d1_seen_booking_same(seen, put);
    if (walker->operation != D1_OP_RESV_CHANGED || seen->rows == NULL || seen->rows->whole_table == 0) return false;
    return d1_seen_booking_held(seen, put);
}

static bool issue_resv(d1_parse_walker *walker) {
    reservations_core core;
    d1_seen_resv put = {.core = &core, .cancelled_utc = cancelled_at(&walker->row)};
    bool issued;
    core_of(&walker->row, &core);
    put.texts = (ev_bytes){.bytes = walker->packed, .len = pack_texts(walker, &core)};
    walker->slice.quiet = left_out(walker, &put);
    issued = put_resv(walker, &put);
    walker->slice.quiet = false;
    return issued;
}

static bool paging_key(d1_parse_walker *walker) {
    if (!d1_parse_column_ok(walker, D1_PARSE_COL_ID) || !d1_parse_column_ok(walker, D1_PARSE_COL_KEY)) {
        walker->envelope.stopped = true;
        return false;
    }
    walker->page.last_ms = walker->row.key_ms;
    memcpy(walker->page.last_row, walker->row.ident, D1_ID_BYTES);
    return true;
}

static void note_checked(d1_parse_walker *walker, bool valid) {
    const d1_parse_row *row = &walker->row;
    d1_parse_checked *checked = &walker->checked;
    d1_arg_change arg;
    memcpy(&arg, walker->arg, sizeof arg);
    if (checked->present || !d1_parse_column_ok(walker, D1_PARSE_COL_ID)) return;
    if (memcmp(row->ident, arg.resv, D1_ID_BYTES) != 0) return;
    checked->present = true;
    checked->valid = valid;
    checked->status = row->status;
    checked->party = row->party;
    checked->arrival_min = row->arrival_min;
    memcpy(checked->table, row->table, RESERVATIONS_TABLE_BYTES);
    checked->notes_hash = d1_text_notes_hash(d1_parse_row_text(row, 3));
}

static void note_order(d1_parse_walker *walker) {
    walker->page.last_good = d1_parse_column_ok(walker, D1_PARSE_COL_ID);
    if (walker->page.last_good) memcpy(walker->page.last_row, walker->row.ident, D1_ID_BYTES);
}

void d1_parse_resv_end(d1_parse_walker *walker) {
    bool valid = resv_valid(walker);
    if (walker->operation == D1_OP_RESV_CHANGED && !paging_key(walker)) return;
    if (walker->operation == D1_OP_RESV_ALL) note_order(walker);
    if (walker->operation == D1_OP_CHECK) note_checked(walker, valid);
    if (!valid) {
        walker->page.skipped = d1_parse_one_more(walker->page.skipped);
        return;
    }
    if (!issue_resv(walker)) return;
    memcpy(walker->page.after_issued, walker->row.ident, D1_ID_BYTES);
    walker->page.flags |= D1_PAGE_ISSUED_ANY;
}
