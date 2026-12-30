#include <stddef.h>
#include <string.h>

#include "lib/ds/docsbook/src/docs_inner.h"

static uint32_t rows_used(uint32_t written, uint32_t most) {
    return written < most ? written : most;
}

static uint32_t place_waiting(const docs_book *book, uint64_t number) {
    for (uint32_t place = 0; number != 0 && book->counts.waiting != 0 && place < DOCS_BOOK_WAITING; place++) {
        if (book->waiting[place].number == number) return place;
    }
    return DOCS_NO_PLACE;
}

const docs_paper_row *docs_open_paper(const docs_book *book, uint64_t number) {
    uint32_t place = place_waiting(book, number);
    if (place != DOCS_NO_PLACE) return &book->waiting[place];
    return number != 0 && book->last_paper.open != 0 && book->last_paper.number == number ? &book->last_paper : NULL;
}

void docs_end_paper(docs_book *book, uint64_t number) {
    uint32_t place = place_waiting(book, number);
    if (book->last_paper.number == number) book->last_paper.open = 0;
    if (place == DOCS_NO_PLACE) return;
    if (book->waiting[place].why == DOCS_WAITS_FOR_ROOM) book->counts.waiting_for_room--;
    memset(&book->waiting[place], 0, sizeof book->waiting[place]);
    book->counts.waiting--;
}

void docs_end_pages(docs_book *book, const uint8_t digest[DOCS_DIGEST_BYTES]) {
    const docs_paper_row *last = &book->last_paper;
    if (last->paper.kind == DOCS_PAPER_PAGES && docs_same_digest(last->paper.digest, digest)) book->last_paper.open = 0;
    for (uint32_t place = 0; book->counts.waiting != 0 && place < DOCS_BOOK_WAITING; place++) {
        const docs_paper_row *row = &book->waiting[place];
        if (row->paper.kind == DOCS_PAPER_PAGES && docs_same_digest(row->paper.digest, digest)) docs_end_paper(book, row->number);
    }
}

const docs_paper_row *docs_book_waits(const docs_book *book, uint64_t after) {
    const docs_paper_row *first = NULL;
    for (uint32_t place = 0; book->counts.waiting != 0 && place < DOCS_BOOK_WAITING; place++) {
        const docs_paper_row *row = &book->waiting[place];
        if (row->number > after && (first == NULL || row->number < first->number)) first = row;
    }
    return first;
}

int64_t docs_book_written_us(const docs_paper_row *row) {
    if (row->paper.agreed_us != 0) return row->paper.agreed_us;
    return row->why == 0 ? 0 : row->at_us;
}

static uint32_t find_handed(const docs_book *book, const docs_item *item) {
    uint32_t next = book->handed_first[item->seq % DOCS_BOOK_HANDED];
    while (next != 0 && !docs_same_item(&book->handed[next - 1].item, item)) next = book->handed[next - 1].next;
    return next == 0 ? DOCS_NO_PLACE : next - 1;
}

static void forget_handed(docs_book *book, uint32_t place) {
    uint32_t *next = &book->handed_first[book->handed[place].item.seq % DOCS_BOOK_HANDED];
    while (*next != 0 && *next != place + 1) next = &book->handed[*next - 1].next;
    if (*next != 0) *next = book->handed[place].next;
}

static uint32_t add_handed(docs_book *book, const docs_item *item) {
    uint32_t place = book->counts.handed % DOCS_BOOK_HANDED;
    uint32_t *first = &book->handed_first[item->seq % DOCS_BOOK_HANDED];
    if (docs_item_is_there(&book->handed[place].item)) forget_handed(book, place);
    book->handed[place] = (docs_handed){.item = *item, .next = *first};
    *first = place + 1;
    book->counts.handed++;
    return place;
}

static uint32_t find_answered(const docs_book *book, uint64_t ask) {
    uint32_t used = rows_used(book->counts.answered, DOCS_BOOK_ANSWERS);
    for (uint32_t place = 0; place < used; place++) {
        if (book->answered[place].ask == ask) return place;
    }
    return DOCS_NO_PLACE;
}

uint32_t docs_book_answer(const docs_book *book, uint64_t ask) {
    uint32_t place = find_answered(book, ask);
    return ask == 0 || place == DOCS_NO_PLACE ? 0 : book->answered[place].document;
}

static bool is_later(const docs_paper_agreed *paper, uint64_t settled, uint16_t place) {
    return paper->settled == settled ? paper->place > place : paper->settled > settled;
}

bool docs_came_before(const docs_book *book, const docs_paper_agreed *paper) {
    uint32_t place;
    if (!docs_item_is_there(&paper->item)) {
        place = find_answered(book, paper->ask);
        return place != DOCS_NO_PLACE && !is_later(paper, book->answered[place].settled, book->answered[place].place);
    }
    place = find_handed(book, &paper->item);
    return place != DOCS_NO_PLACE && !is_later(paper, book->handed[place].settled, book->handed[place].place);
}

bool docs_is_older_answer(const docs_book *book, const docs_paper_agreed *paper) {
    uint32_t place = docs_item_is_there(&paper->item) ? DOCS_NO_PLACE : find_answered(book, paper->ask);
    return place != DOCS_NO_PLACE && !is_later(paper, book->answered[place].document_settled, book->answered[place].document_place);
}

static bool is_earlier_answer(const docs_paper_row *row, const docs_opened *event) {
    if (row->paper.ask != event->ask || docs_item_is_there(&row->paper.item)) return false;
    return event->agreed == 0 || row->number < event->agreed;
}

bool docs_owner_answer_waits(const docs_book *book, const docs_opened *event) {
    for (uint32_t place = 0; book->counts.waiting != 0 && place < DOCS_BOOK_WAITING; place++) {
        const docs_paper_row *row = &book->waiting[place];
        if (row->paper.author_kind == DOCS_BY_OWNER && is_earlier_answer(row, event)) return true;
    }
    return false;
}

static docs_answered *newest_answered(docs_book *book, uint64_t ask) {
    uint32_t place = find_answered(book, ask);
    docs_answered *newest = &book->answered[book->counts.answered % DOCS_BOOK_ANSWERS];
    docs_answered row = {.ask = ask};
    if (place != DOCS_NO_PLACE) {
        row = book->answered[place];
        memset(&book->answered[place], 0, sizeof book->answered[place]);
    }
    *newest = row;
    book->counts.answered++;
    return newest;
}

static void remember_answered(docs_book *book, const docs_paper_agreed *paper) {
    docs_answered *row = newest_answered(book, paper->ask);
    row->settled = paper->settled;
    row->place = paper->place;
}

static void remember_handed(docs_book *book, const docs_paper_agreed *paper) {
    uint32_t place = add_handed(book, &paper->item);
    book->handed[place].settled = paper->settled;
    book->handed[place].place = paper->place;
}

void docs_answered_by(docs_book *book, const docs_paper_agreed *paper, uint32_t document) {
    uint32_t place = find_answered(book, paper->ask);
    if (place == DOCS_NO_PLACE) return;
    book->answered[place].document = document;
    book->answered[place].document_settled = paper->settled;
    book->answered[place].document_place = paper->place;
}

void docs_fold_paper_agreed(docs_book *book, const docs_record *record) {
    const docs_paper_agreed *event = record->event;
    ev_bytes title = docs_event_text(record->entry, event, DOCS_FIRST_TEXT);
    docs_paper_row *last = &book->last_paper;
    if (docs_item_is_there(&event->item)) {
        remember_handed(book, event);
    } else {
        remember_answered(book, event);
    }
    memset(last, 0, sizeof *last);
    last->paper = *event;
    last->number = record->number;
    last->at_us = docs_known_time(record->time_us);
    last->open = 1;
    memcpy(last->title, title.bytes, title.len);
}

void docs_fold_paper_waits(docs_book *book, const docs_record *record) {
    const docs_paper_waits *event = record->event;
    uint32_t place = 0;
    book->last_paper.open = 0;
    if (event->why == DOCS_WAITS_IN_THE_LOG) {
        book->counts.waiting_in_the_log++;
        return;
    }
    while (book->waiting[place].number != 0) place++;
    book->waiting[place] = book->last_paper;
    book->waiting[place].why = event->why;
    book->counts.waiting++;
    if (event->why == DOCS_WAITS_FOR_ROOM) book->counts.waiting_for_room++;
}

void docs_fold_refused(docs_book *book, const docs_record *record) {
    const docs_refused *event = record->event;
    docs_end_paper(book, event->about);
}

static void close_waiting(docs_book *book, const docs_work *work, int64_t closed_us, uint8_t how) {
    for (uint32_t place = 0; book->counts.waiting != 0 && place < DOCS_BOOK_WAITING; place++) {
        docs_paper_row *row = &book->waiting[place];
        docs_work held = docs_work_of(&row->paper.item, row->paper.item_number);
        if (row->number == 0 || row->closed_us != 0 || !docs_book_same_work(&held, work)) continue;
        row->closed_us = closed_us;
        row->closed_how = how;
    }
}

void docs_fold_item_closed(docs_book *book, const docs_record *record) {
    const docs_item_closed *event = record->event;
    docs_work work = docs_work_of(&event->item, event->item_number);
    int64_t closed_us = docs_known_time(record->time_us);
    for (uint32_t place = 0; place < book->counts.documents_end; place++) {
        const docs_slot *slot = &book->slots[place];
        if (slot->home.item.seq != work.item.seq && slot->home.number != work.number) continue;
        if (slot->document == 0 || book->sheets[place].closed_us != 0 || !docs_book_same_work(&slot->home, &work)) continue;
        book->sheets[place].closed_us = closed_us;
        book->sheets[place].closed_how = event->how;
        docs_renew_reason(book, slot->document);
    }
    close_waiting(book, &work, closed_us, event->how);
}
