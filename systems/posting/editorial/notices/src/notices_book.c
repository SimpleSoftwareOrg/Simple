#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/notices/notices.h"

typedef struct book {
    const notices_facts *facts;
    editorial_notices_row *rows;
    uint32_t count;
} book;

static bool same_alert(const editorial_notices_row *left, const editorial_notices_row *right) {
    return left->kind == right->kind && memcmp(left->subject, right->subject, EDITORIAL_ID_BYTES) == 0;
}

static bool is_open(const posting_alerts_state *alerts, const editorial_notices_row *row) {
    for (uint32_t slot = 0; slot < POSTING_ALERTS_CAP; slot++) {
        const posting_alert_record *record = &alerts->records[slot];
        if (record->active == 0 || record->kind != row->kind || record->first_us != row->opened_us) continue;
        if (memcmp(record->subject, row->subject, EDITORIAL_ID_BYTES) == 0) return true;
    }
    return false;
}

static void keep(book *next, bool open) {
    const notices_state *state = next->facts->state;
    uint32_t fresh = next->count;
    for (uint32_t index = 0; index < state->told_count && next->count < EDITORIAL_NOTICES_ROWS_MAX; index++) {
        const editorial_notices_row *row = &state->told[index];
        bool again = next->facts->now_us - row->told_us < (int64_t)NOTICES_AGAIN_S * CORE_MICROS_PER_SECOND;
        bool taken = false;
        if (is_open(next->facts->words.alerts, row) != open || (!open && !again)) continue;
        for (uint32_t place = 0; place < fresh && !taken; place++) taken = same_alert(&next->rows[place], row);
        if (taken) continue;
        next->rows[next->count] = *row;
        next->count += 1u;
    }
}

uint32_t notices_rows(const notices_facts *facts, const notice_words_list *list, editorial_notices_row *rows) {
    book next = {.facts = facts, .rows = rows};
    memset(rows, 0, EDITORIAL_NOTICES_ROWS_MAX * sizeof *rows);
    for (uint32_t index = 0; index < list->count; index++) {
        const posting_alert_record *record = &facts->words.alerts->records[list->slots[index]];
        editorial_notices_row *row = &rows[next.count];
        *row = (editorial_notices_row){.opened_us = record->first_us, .told_us = facts->now_us, .kind = record->kind,
                                       .reason = record->reason};
        memcpy(row->subject, record->subject, EDITORIAL_ID_BYTES);
        next.count += 1u;
    }
    keep(&next, true);
    keep(&next, false);
    return next.count;
}
