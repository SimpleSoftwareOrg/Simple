#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/lines_book/src/lines_book_part.h"

enum { LINE_BYTES = sizeof(invoices_line) };

static void count_up(uint32_t *counter) {
    if (*counter < UINT32_MAX) (*counter)++;
}

static bool event_holds(const invoices_lines_set *event, ev_bytes tail) {
    if (event->invoice == 0u || event->invoice > INVOICES_ID_MAX || event->count > INVOICES_LINES_PART_MAX) return false;
    if (event->parts == 0u || event->parts > INVOICES_LINES_PARTS_MAX || event->part >= event->parts) return false;
    return tail.len == (uint32_t)event->count * LINE_BYTES;
}

static lines_book_set *latest(lines_book_book *book) {
    if (book->submitted == 0u) return NULL;
    return &book->sets[(book->submitted - 1u) % LINES_BOOK_SETS];
}

static lines_book_set *open_set(lines_book_book *book, const invoices_lines_set *event) {
    lines_book_set *set = &book->sets[book->submitted % LINES_BOOK_SETS];
    if (event->part != 0u) {
        set = latest(book);
        if (set == NULL || set->invoice != event->invoice || set->parts != event->parts || set->seen != event->part) return NULL;
        return set;
    }
    memset(set, 0, sizeof *set);
    set->invoice = event->invoice;
    set->issued = event->issued;
    set->first = book->written;
    set->parts = event->parts;
    memcpy(set->eik, event->eik, sizeof set->eik);
    book->submitted++;
    return set;
}

static void append(lines_book_book *book, lines_book_set *set, const invoices_lines_set *event, ev_bytes tail) {
    for (uint32_t index = 0; index < event->count; index++) {
        lines_book_line *kept = &book->lines[book->written % LINES_BOOK_LINES];
        memset(kept, 0, sizeof *kept);
        kept->invoice = event->invoice;
        memcpy(&kept->line, tail.bytes + (size_t)index * LINE_BYTES, LINE_BYTES);
        book->written++;
        set->count++;
    }
    set->seen++;
}

void lines_book_lines_on_lines_set(lines_book_book *book, const ev_head *head, const invoices_lines_set *event, ev_bytes tail) {
    lines_book_set *set;
    (void)head;
    if (!event_holds(event, tail)) {
        count_up(&book->refused);
        return;
    }
    set = open_set(book, event);
    if (set == NULL) {
        count_up(&book->refused);
        return;
    }
    append(book, set, event, tail);
    count_up(&book->kept);
}

const lines_book_set *lines_book_find(const lines_book_book *book, uint32_t invoice) {
    uint32_t sets = book == NULL ? 0u : book->submitted;
    if (invoice == 0u || sets == 0u) return NULL;
    for (uint32_t back = 1; back <= sets && back <= LINES_BOOK_SETS; back++) {
        const lines_book_set *set = &book->sets[(sets - back) % LINES_BOOK_SETS];
        if (set->invoice == invoice) return set;
    }
    return NULL;
}

bool lines_book_kept(const lines_book_book *book, const lines_book_set *set) {
    if (book == NULL || set == NULL || set->count > LINES_BOOK_LINES) return false;
    return book->written - set->first <= LINES_BOOK_LINES;
}

const invoices_line *lines_book_line_at(const lines_book_book *book, const lines_book_set *set, uint32_t index) {
    if (!lines_book_kept(book, set) || index >= set->count) return NULL;
    return &book->lines[(set->first + index) % LINES_BOOK_LINES].line;
}
