#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/invoices/lines_book/lines_book.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { SET_BYTES = sizeof(invoices_lines_set), LINE_BYTES = sizeof(invoices_line), STEP_BYTES = 5 };

static lines_book_state state;
static unsigned char payload[SET_BYTES + (INVOICES_LINES_PART_MAX + 2) * LINE_BYTES];

static void fold_one(const uint8_t *step) {
    const ev_fold *fold = &lines_book_module.selectors[0].folds[0];
    invoices_lines_set event = {.invoice = 1u + step[0] % 300u, .part = step[1] % 4u, .parts = 1u + step[2] % 4u,
                                .count = step[3] % 34u, .issued = 20000};
    uint32_t lines = step[4] == 7u ? event.count + 1u : event.count;
    ev_head head = {.len = SET_BYTES + lines * LINE_BYTES, .kind = fold->kind, .seq = 1};
    memcpy(payload, &event, sizeof event);
    memset(payload + SET_BYTES, step[4], lines * LINE_BYTES);
    fold->fold(&state, &head, payload);
}

static bool found_holds(uint32_t invoice) {
    const lines_book_set *set = lines_book_find(&state.book, invoice);
    if (set == NULL) return true;
    if (set->invoice != invoice || set->seen > set->parts || set->count > set->seen * INVOICES_LINES_PART_MAX) return false;
    if (lines_book_kept(&state.book, set) != (state.book.written - set->first <= LINES_BOOK_LINES)) return false;
    return lines_book_line_at(&state.book, set, set->count) == NULL;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&state, 0, sizeof state);
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) {
        fold_one(data + place);
        if (!found_holds(1u + data[place] % 300u) || state.book.kept + state.book.refused != place / STEP_BYTES + 1u) abort();
    }
    return 0;
}
