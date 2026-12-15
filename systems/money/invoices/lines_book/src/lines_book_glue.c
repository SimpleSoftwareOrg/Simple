#include <stddef.h>
#include <string.h>

#include "systems/money/invoices/lines_book/src/lines_book_part.h"

static void lines_book_lines_thunk_lines_set(void *state, const ev_head *head, const unsigned char *payload) {
    invoices_lines_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    lines_book_lines_on_lines_set(state, head, &event, tail);
}

static const ev_fold lines_book_lines_folds[] = {
    {.kind = INVOICES_LINES_SET, .least = sizeof(invoices_lines_set), .entry = &invoices_lines_set_entry,
     .fold = lines_book_lines_thunk_lines_set},
};

static const ev_selector lines_book_selectors[] = {
    {.name = "invoices.lines", .offset = offsetof(lines_book_state, book), .bytes = sizeof(lines_book_book),
     .folds = lines_book_lines_folds, .fold_count = sizeof lines_book_lines_folds / sizeof lines_book_lines_folds[0]},
};

const ev_module lines_book_module = {
    .name = "invoices.lines_book",
    .selectors = lines_book_selectors,
    .selector_count = sizeof lines_book_selectors / sizeof lines_book_selectors[0],
    .state_bytes = sizeof(lines_book_state),
};
