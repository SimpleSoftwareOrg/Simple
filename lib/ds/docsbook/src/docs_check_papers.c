#include <stddef.h>
#include <string.h>

#include "lib/ds/docsbook/src/docs_inner.h"

bool docs_paper_makes(const docs_paper_agreed *paper, uint8_t kind) {
    if (paper->kind == DOCS_PAPER_DESIGN) return kind == DOCS_DESIGN;
    return paper->kind == DOCS_PAPER_DECISION && kind == DOCS_DECISION;
}

static bool paper_says(const docs_paper_agreed *paper, const docs_version_set *event) {
    if (paper->settled != event->settled || paper->how != event->how || paper->origin != event->origin) return false;
    if (paper->author_kind != event->author_kind || paper->person != event->person || paper->run != event->run) return false;
    return paper->bytes == event->bytes && docs_same_digest(paper->digest, event->digest) &&
           docs_same_item(&paper->item, &event->item) && paper->item_number == event->item_number;
}

static bool paper_belongs(const docs_book *book, const docs_paper_row *row, const docs_version_set *event) {
    const docs_line *line = docs_book_line(book, event->document);
    const docs_sheet *sheet = docs_book_sheet(book, event->document);
    const docs_slot *slot = docs_book_slot(book, event->document);
    docs_work work = docs_work_of(&row->paper.item, row->paper.item_number);
    ev_bytes title = {.bytes = row->title, .len = row->paper.title_bytes};
    ev_bytes held = {.bytes = sheet->title, .len = sheet->title_bytes};
    if (!docs_paper_makes(&row->paper, line->kind) || !docs_same_text(title, held)) return false;
    if (event->base != 0 && line->kind != DOCS_DESIGN) return false;
    if (row->paper.ask != 0 && row->paper.ask != sheet->ask) return false;
    return docs_book_same_work(&slot->home, &work) || (event->base == 0 && !docs_work_is_there(&work) && !docs_work_is_there(&slot->home));
}

static docs_answer check_agreed(const docs_book *book, const docs_version_set *event) {
    const docs_paper_row *row = docs_open_paper(book, event->agreed);
    if (row == NULL || !paper_says(&row->paper, event)) return DOCS_FIELDS_CONTRADICT;
    if (event->settled <= docs_book_sheet(book, event->document)->settled) return DOCS_OLDER_PAPER;
    if (docs_is_older_answer(book, &row->paper)) return DOCS_OLDER_PAPER;
    if (!paper_belongs(book, row, event)) return DOCS_FIELDS_CONTRADICT;
    return docs_book_written_us(row) == event->written_us ? DOCS_ALLOWED : DOCS_FIELDS_CONTRADICT;
}

static docs_answer check_brought_back(const docs_book *book, const docs_version_set *event) {
    const docs_version_row *older = docs_book_version(book, event->document, event->brought_back);
    if (older == NULL) return DOCS_HAS_LEFT;
    if (event->agreed != 0 || !docs_same_digest(older->digest, event->digest)) return DOCS_FIELDS_CONTRADICT;
    return older->origin == event->origin && older->bytes == event->bytes ? DOCS_ALLOWED : DOCS_FIELDS_CONTRADICT;
}

docs_answer docs_check_text(const docs_book *book, const docs_version_set *event) {
    const docs_line *line = docs_book_line(book, event->document);
    if (event->brought_back != 0) return check_brought_back(book, event);
    if (event->agreed != 0) return check_agreed(book, event);
    return event->origin < docs_line_origin(line) ? DOCS_FIELDS_CONTRADICT : DOCS_ALLOWED;
}

docs_answer docs_check_checked(const docs_book *book, const docs_record *wish) {
    const docs_checked *event = wish->event;
    const docs_line *line = docs_book_line(book, event->document);
    if (line == NULL) return DOCS_NOT_THERE;
    if (docs_book_sheet(book, event->document) == NULL) return DOCS_HAS_LEFT;
    return event->version == line->version ? DOCS_ALLOWED : DOCS_NEWER_VERSION;
}

docs_answer docs_check_doubted(const docs_book *book, const docs_record *wish) {
    const docs_doubted *event = wish->event;
    const docs_line *line = docs_book_line(book, event->document);
    const docs_sheet *sheet = docs_book_sheet(book, event->document);
    if (line == NULL) return DOCS_NOT_THERE;
    if (sheet == NULL) return DOCS_HAS_LEFT;
    if (event->version != line->version) return DOCS_NEWER_VERSION;
    if (line->state != DOCS_CURRENT) return DOCS_STATE_FORBIDS;
    if (sheet->doubt != 0) return DOCS_NOTHING_NEW;
    if (event->landed != book->last_landing.number) return DOCS_FIELDS_CONTRADICT;
    return event->folder == docs_book_hit(book, event->document) ? DOCS_ALLOWED : DOCS_NOT_HIT;
}

docs_answer docs_check_left(const docs_book *book, const docs_record *wish) {
    const docs_left *event = wish->event;
    const docs_slot *slot = docs_book_slot(book, event->document);
    if (docs_book_line(book, event->document) == NULL) return DOCS_NOT_THERE;
    if (slot == NULL) return DOCS_HAS_LEFT;
    if (slot->leaves_why != event->why || slot->leaves_us != event->since_us) return DOCS_NO_REASON;
    if (docs_has_stayed(event->since_us, docs_known_time(wish->time_us))) return DOCS_ALLOWED;
    return event->early != 0 && docs_needs_a_place(book, 0) ? DOCS_ALLOWED : DOCS_TOO_EARLY;
}

docs_answer docs_check_paper_agreed(const docs_book *book, const docs_record *wish) {
    return docs_came_before(book, wish->event) ? DOCS_NOTHING_NEW : DOCS_ALLOWED;
}

static bool is_the_last_paper(const docs_book *book, const docs_paper_waits *event) {
    const docs_paper_row *last = &book->last_paper;
    docs_paper_agreed paper;
    ev_bytes title = {.bytes = last->title, .len = last->paper.title_bytes};
    docs_paper_that_waits(event, &paper);
    return last->open != 0 && last->number == event->agreed && memcmp(&last->paper, &paper, sizeof paper) == 0 &&
           docs_same_text(title, docs_event_text(&docs_paper_waits_entry, event, DOCS_FIRST_TEXT));
}

docs_answer docs_check_paper_waits(const docs_book *book, const docs_record *wish) {
    const docs_paper_waits *event = wish->event;
    bool has_room = book->counts.waiting < docs_room(book->limits.waiting, DOCS_BOOK_WAITING);
    bool list_is_full = book->counts.all >= docs_room(book->limits.all, DOCS_BOOK_ALL);
    if (!is_the_last_paper(book, event)) return DOCS_FIELDS_CONTRADICT;
    if (event->why == DOCS_WAITS_FOR_ROOM && docs_has_place(book) && !list_is_full) return DOCS_FIELDS_CONTRADICT;
    if (event->why == DOCS_WAITS_IN_THE_LOG) return has_room ? DOCS_FIELDS_CONTRADICT : DOCS_ALLOWED;
    return has_room ? DOCS_ALLOWED : DOCS_BOOK_IS_FULL;
}

docs_answer docs_check_folders_landed(const docs_book *book, const docs_record *wish) {
    const docs_folders_landed *event = wish->event;
    for (uint32_t index = 0; index < DOCS_BOOK_COMMITS; index++) {
        const docs_commit *known = &book->commits[index];
        if (known->project == event->project && docs_same_digest(known->commit, event->commit)) return DOCS_NOTHING_NEW;
    }
    return DOCS_ALLOWED;
}

docs_answer docs_check_refused(const docs_book *book, const docs_record *wish) {
    const docs_refused *event = wish->event;
    const docs_line *line = docs_book_line(book, event->document);
    const docs_paper_row *row = docs_open_paper(book, event->about);
    if (event->reason != DOCS_REFUSED_SAME_TEXT) return DOCS_ALLOWED;
    if (line == NULL) return DOCS_NOT_THERE;
    if (docs_book_sheet(book, event->document) == NULL || line->state > DOCS_CURRENT) return DOCS_STATE_FORBIDS;
    if (event->newest != line->version || event->version > line->version) return DOCS_FIELDS_CONTRADICT;
    if (row == NULL) return DOCS_ALLOWED;
    return event->version == line->version && docs_same_digest(row->paper.digest, line->digest) ? DOCS_ALLOWED : DOCS_FIELDS_CONTRADICT;
}

docs_answer docs_check_version_wanted(const docs_book *book, const docs_record *wish) {
    const docs_version_wanted *event = wish->event;
    const docs_line *line = docs_book_line(book, event->document);
    const docs_version_row *row = docs_book_version(book, event->document, event->version);
    const uint8_t *digest;
    uint32_t bytes = 0;
    if (line == NULL || event->version > line->version) return DOCS_NOT_THERE;
    digest = line->digest;
    if (row != NULL) {
        digest = row->digest;
        bytes = row->bytes;
    } else if (event->version != line->version) {
        return DOCS_HAS_LEFT;
    }
    return event->bytes == bytes && docs_same_digest(digest, event->digest) ? DOCS_ALLOWED : DOCS_FIELDS_CONTRADICT;
}
