#include <string.h>

#include "lib/ds/docsbook/src/docs_inner.h"

enum { MARK = 8 };

static void set_mark(docs_line *line, uint8_t author_kind) {
    if (author_kind == DOCS_BY_OWNER) line->origin_and_mark |= MARK;
}

static docs_words keep_words(docs_book *book, ev_bytes text) {
    docs_words words = {0};
    uint32_t place = book->counts.reason_bytes % DOCS_BOOK_REASON_BYTES;
    if (text.len == 0) return words;
    if (DOCS_BOOK_REASON_BYTES - place < text.len) {
        book->counts.reason_bytes += DOCS_BOOK_REASON_BYTES - place;
        place = 0;
    }
    words.place = book->counts.reason_bytes;
    memcpy(book->reasons + place, text.bytes, text.len);
    book->counts.reason_bytes += text.len;
    return words;
}

void docs_fold_opened(docs_book *book, const docs_record *record) {
    const docs_opened *event = record->event;
    ev_bytes title = docs_event_text(record->entry, event, DOCS_FIRST_TEXT);
    uint32_t place = docs_take_place(book, event->document);
    docs_sheet *sheet = &book->sheets[place];
    docs_line *line = &book->lines[event->document - 1];
    book->counts.all++;
    line->project = event->project;
    line->state = DOCS_DRAFT;
    line->kind = event->kind;
    line->class = event->class;
    set_mark(line, event->author_kind);
    book->slots[place].home = docs_work_of(&event->item, event->item_number);
    sheet->ask = event->ask;
    memcpy(sheet->source_digest, event->source_digest, sizeof sheet->source_digest);
    sheet->source_part = event->source_part;
    sheet->source_parts = event->source_parts;
    sheet->title_bytes = event->title_bytes;
    memcpy(sheet->title, title.bytes, title.len);
}

static int64_t written_time(const docs_version_set *event, int64_t time_us) {
    int64_t now_us = docs_known_time(time_us);
    if (event->written_us == 0) return now_us;
    return now_us > 0 && event->written_us > now_us ? now_us : event->written_us;
}

static void keep_version(docs_book *book, const docs_record *record, docs_sheet *sheet) {
    const docs_version_set *event = record->event;
    docs_version_row *row = &sheet->versions[(event->version - 1) % DOCS_BOOK_VERSIONS];
    docs_version_row next = {.run = event->run, .written_us = written_time(event, record->time_us), .bytes = event->bytes,
                             .brought_back = event->brought_back, .author_kind = event->author_kind, .origin = event->origin,
                             .how = event->how, .moved_in = event->moved_in, .source_author = event->source_author};
    memcpy(next.digest, event->digest, sizeof next.digest);
    next.why = keep_words(book, docs_event_text(record->entry, event, DOCS_FIRST_TEXT));
    next.why.person = event->person;
    next.why.bytes = event->why_bytes;
    next.why.seal = event->why_seal;
    *row = next;
}

static void follow_work(docs_slot *slot, docs_sheet *sheet, const docs_work *work) {
    sheet->newest_work = *work;
    if (!docs_work_is_there(work)) return;
    if (!docs_book_same_work(&slot->home, work)) {
        slot->home = *work;
        sheet->closed_us = 0;
        sheet->closed_how = 0;
    }
    if (!docs_item_is_there(&slot->home.item)) slot->home.item = work->item;
    if (slot->home.number == 0) slot->home.number = work->number;
}

static void take_paper(docs_book *book, const docs_record *record, docs_sheet *sheet) {
    const docs_version_set *event = record->event;
    const docs_paper_row *row = docs_open_paper(book, event->agreed);
    if (row == NULL) return;
    sheet->settled = event->settled;
    sheet->settled_how = event->how;
    sheet->paper = row->paper.paper;
    if (row->closed_us != 0) {
        sheet->closed_us = row->closed_us;
        sheet->closed_how = row->closed_how;
    }
    if (!docs_item_is_there(&row->paper.item)) {
        sheet->closed_us = docs_known_time(record->time_us);
        docs_answered_by(book, &row->paper, event->document);
    }
    docs_end_paper(book, event->agreed);
}

void docs_fold_version_set(docs_book *book, const docs_record *record) {
    const docs_version_set *event = record->event;
    uint32_t place = docs_place(book, event->document);
    docs_sheet *sheet = &book->sheets[place];
    docs_line *line = &book->lines[event->document - 1];
    docs_work work = docs_work_of(&event->item, event->item_number);
    keep_version(book, record, sheet);
    follow_work(&book->slots[place], sheet, &work);
    take_paper(book, record, sheet);
    memcpy(line->digest, event->digest, sizeof line->digest);
    line->version = event->version;
    line->origin_and_mark = event->origin | (line->origin_and_mark & MARK);
    set_mark(line, event->author_kind);
    docs_take_doubt_away(sheet);
    docs_renew_reason(book, event->document);
}

static void keep_state_reason(docs_book *book, const docs_record *record, docs_sheet *sheet) {
    const docs_state_set *event = record->event;
    sheet->state_number = record->number;
    sheet->state_us = docs_known_time(record->time_us);
    sheet->state_reason = keep_words(book, docs_event_text(record->entry, event, DOCS_FIRST_TEXT));
    sheet->state_reason.person = event->person;
    sheet->state_reason.bytes = event->reason_bytes;
    sheet->state_reason.seal = event->reason_seal;
}

void docs_fold_state_set(docs_book *book, const docs_record *record) {
    const docs_state_set *event = record->event;
    uint32_t place = docs_place(book, event->document);
    docs_line *line = &book->lines[event->document - 1];
    set_mark(line, event->author_kind);
    if (event->state == line->state) return;
    line->state = event->state;
    line->by_document = event->by_document;
    if (place == DOCS_NO_PLACE) return;
    keep_state_reason(book, record, &book->sheets[place]);
    docs_renew_reason(book, event->document);
}

void docs_fold_changed(docs_book *book, const docs_record *record) {
    const docs_changed *event = record->event;
    ev_bytes title = docs_event_text(record->entry, event, DOCS_FIRST_TEXT);
    uint32_t place = docs_place(book, event->document);
    docs_line *line = &book->lines[event->document - 1];
    line->project = event->project;
    line->kind = event->kind;
    line->class = event->class;
    if (place == DOCS_NO_PLACE) return;
    memset(book->sheets[place].title, 0, sizeof book->sheets[place].title);
    memcpy(book->sheets[place].title, title.bytes, title.len);
    book->sheets[place].title_bytes = event->title_bytes;
    docs_renew_reason(book, event->document);
}

void docs_fold_left(docs_book *book, const docs_record *record) {
    const docs_left *event = record->event;
    uint32_t place = docs_place(book, event->document);
    while (book->sheets[place].first_link != 0) docs_drop_link(book, book->sheets[place].first_link - 1);
    docs_free_place(book, event->document);
}

void docs_fold_linked(docs_book *book, const docs_record *record) {
    const docs_linked *event = record->event;
    uint32_t place = docs_find_link(book, event);
    if (place == DOCS_NO_PLACE) {
        docs_add_link(book, record);
    } else {
        book->links[place].makers ^= 1u << event->made_by;
        if (book->links[place].makers == 0) docs_drop_link(book, place);
    }
    docs_renew_reason(book, event->document);
    if (event->is_on == 1 && event->target_kind == DOCS_TARGET_PAGES) docs_end_pages(book, event->target_digest);
}
