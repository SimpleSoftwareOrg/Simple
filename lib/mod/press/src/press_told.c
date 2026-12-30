#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/narrow.h"
#include "lib/mod/press/src/press_glue.h"
#include "lib/view/rows/rows.h"

enum { PRESS_UTF8_MARK_MASK = 0xC0, PRESS_UTF8_MARK = 0x80 };

static uint32_t press_whole_bytes(const char *text, uint32_t bytes) {
    uint32_t kept = bytes > PRESS_TOLD_BYTES ? PRESS_TOLD_BYTES : bytes;
    while (kept > 0u && kept < bytes && ((uint8_t)text[kept] & PRESS_UTF8_MARK_MASK) == PRESS_UTF8_MARK) kept--;
    return kept;
}

static void press_keep_told(press_row *row, const char *text, uint32_t bytes) {
    uint32_t whole = bytes > 0u && text[bytes - 1u] == '\n' ? bytes - 1u : bytes;
    uint32_t kept = press_whole_bytes(text, whole);
    memset(row->told, 0, sizeof row->told);
    memcpy(row->told, text, kept);
    row->told_bytes = core_at_most_u16(kept, PRESS_TOLD_BYTES);
    row->told_cut = kept < whole ? 1u : 0u;
}

void press_book_on_reply(press_book *state, const ev_head *head, const call_reply *event, ev_bytes tail) {
    core_buf_t text;
    uint32_t slot;
    press_row *row;
    (void)head;
    if (!press_book_configured(state) || event->is_error != 1u) return;
    slot = press_find_conn(state, event->conn);
    if (slot >= state->book_cap || state->rows[slot].outcome != 0u) return;
    row = &state->rows[slot];
    if (!core_buf_init(&text, state->told_room, sizeof state->told_room)) return;
    uint32_t rendered = 0;
    if (rows_render(tail.bytes, tail.len, &text) == ROWS_RENDERED && core_narrow_u32(core_buf_len(&text), &rendered)) {
        press_keep_told(row, state->told_room, rendered);
    } else {
        row->told_cut = 1u;
    }
    memset(state->told_room, 0, sizeof state->told_room);
}

press_status press_was(const press_book *book, const uint8_t number[PRESS_NUMBER_BYTES], uint32_t person,
                       const press_row **row) {
    uint32_t slot;
    if (row == NULL) return PRESS_STATUS_UNKNOWN;
    *row = NULL;
    if (book == NULL || number == NULL || person == 0u || !press_book_configured(book)) return PRESS_STATUS_UNKNOWN;
    if (!press_number_nonzero(number)) return PRESS_STATUS_UNKNOWN;
    slot = press_find_number(book, number);
    if (slot >= book->book_cap || book->rows[slot].person != person) return PRESS_STATUS_UNKNOWN;
    *row = &book->rows[slot];
    return press_status_of_outcome(book->rows[slot].outcome);
}
