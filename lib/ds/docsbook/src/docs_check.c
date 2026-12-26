#include <stddef.h>

#include "lib/ds/docsbook/src/docs_inner.h"

static bool only_an_owner(const docs_line *line, uint8_t kind, uint8_t author_kind) {
    if (author_kind == DOCS_BY_OWNER || !docs_line_has_mark(line)) return false;
    return line->kind == DOCS_DECISION || kind == DOCS_DECISION;
}

static bool in_force(const docs_line *line) {
    return line->state == DOCS_DRAFT || line->state == DOCS_CURRENT;
}

static bool owner_has_answered(const docs_book *book, const docs_opened *event) {
    const docs_line *earlier = docs_book_line(book, docs_book_answer(book, event->ask));
    if (event->ask == 0 || event->author_kind == DOCS_BY_OWNER) return false;
    if (docs_owner_answer_waits(book, event)) return true;
    return earlier != NULL && in_force(earlier) && only_an_owner(earlier, event->kind, event->author_kind);
}

static bool paper_opens(const docs_paper_row *row, const docs_opened *event) {
    const docs_paper_agreed *paper = &row->paper;
    ev_bytes title = {.bytes = row->title, .len = paper->title_bytes};
    if (!docs_paper_makes(paper, event->kind)) return false;
    if (paper->project != event->project || paper->class != event->class || paper->ask != event->ask) return false;
    if (paper->person != event->person || paper->author_kind != event->author_kind || paper->run != event->run) return false;
    return docs_same_item(&paper->item, &event->item) && paper->item_number == event->item_number &&
           docs_same_text(title, docs_event_text(&docs_opened_entry, event, DOCS_FIRST_TEXT));
}

static bool is_that_design(const docs_book *book, uint32_t place, const docs_paper_row *row) {
    const docs_line *line = docs_book_line(book, book->slots[place].document);
    ev_bytes title = {.bytes = row->title, .len = row->paper.title_bytes};
    ev_bytes held = {.bytes = book->sheets[place].title, .len = book->sheets[place].title_bytes};
    return line->kind == DOCS_DESIGN && in_force(line) && docs_same_text(title, held);
}

static bool design_is_there(const docs_book *book, const docs_paper_row *row) {
    docs_work work = docs_work_of(&row->paper.item, row->paper.item_number);
    if (row->paper.kind != DOCS_PAPER_DESIGN) return false;
    for (uint32_t place = 0; place < book->counts.documents_end; place++) {
        const docs_slot *slot = &book->slots[place];
        if (slot->home.item.seq != work.item.seq && slot->home.number != work.number) continue;
        if (slot->document != 0 && docs_book_same_work(&slot->home, &work) && is_that_design(book, place, row)) return true;
    }
    return false;
}

docs_answer docs_check_opened(const docs_book *book, const docs_record *wish) {
    const docs_opened *event = wish->event;
    const docs_paper_row *paper = docs_open_paper(book, event->agreed);
    if (book->counts.all >= docs_room(book->limits.all, DOCS_BOOK_ALL)) return DOCS_LIST_IS_FULL;
    if (!docs_has_place(book)) return DOCS_BOOK_IS_FULL;
    if (event->document != book->counts.all + 1) return DOCS_FIELDS_CONTRADICT;
    if (owner_has_answered(book, event)) return DOCS_OWNER_DECIDES;
    if (event->agreed == 0) return DOCS_ALLOWED;
    if (paper == NULL || !paper_opens(paper, event)) return DOCS_FIELDS_CONTRADICT;
    if (docs_is_older_answer(book, &paper->paper)) return DOCS_OLDER_PAPER;
    return design_is_there(book, paper) ? DOCS_SAME_TEXT : DOCS_ALLOWED;
}

docs_answer docs_check_version_set(const docs_book *book, const docs_record *wish) {
    const docs_version_set *event = wish->event;
    const docs_line *line = docs_book_line(book, event->document);
    if (line == NULL) return DOCS_NOT_THERE;
    if (docs_book_sheet(book, event->document) == NULL) return DOCS_HAS_LEFT;
    if (event->base != line->version) return DOCS_NEWER_VERSION;
    if (only_an_owner(line, line->kind, event->author_kind)) return DOCS_OWNER_DECIDES;
    if (!in_force(line)) return DOCS_STATE_FORBIDS;
    if (line->version != 0 && docs_same_digest(line->digest, event->digest)) return DOCS_SAME_TEXT;
    return docs_check_text(book, event);
}

static bool makes_a_circle(const docs_book *book, uint32_t document, uint32_t by_document) {
    uint32_t next = by_document;
    for (uint32_t steps = 0; next != 0 && steps <= book->counts.all; steps++) {
        const docs_line *line = docs_book_line(book, next);
        if (next == document) return true;
        next = line == NULL ? 0 : line->by_document;
    }
    return false;
}

static docs_answer check_replaced(const docs_book *book, const docs_state_set *event) {
    const docs_line *newer = docs_book_line(book, event->by_document);
    if (makes_a_circle(book, event->document, event->by_document)) return DOCS_CIRCLE;
    if (newer == NULL) return DOCS_OTHER_NOT_THERE;
    if (newer->state != DOCS_CURRENT) return DOCS_STATE_FORBIDS;
    if (event->cause != DOCS_CAUSE_NEWER_DESIGN) return DOCS_ALLOWED;
    return docs_book_gives_way(book, event->document, event->by_document) == DOCS_WAY_FREE ? DOCS_ALLOWED : DOCS_STATE_FORBIDS;
}

static bool may_become(const docs_book *book, const docs_line *line, const docs_state_set *event) {
    const docs_line *newer = docs_book_line(book, line->by_document);
    switch (line->state) {
    case DOCS_DRAFT: return event->state != DOCS_DRAFT;
    case DOCS_CURRENT:
        if (event->state == DOCS_CURRENT) return event->author_kind == DOCS_BY_OWNER && !docs_line_has_mark(line);
        return event->state != DOCS_DRAFT;
    case DOCS_REPLACED: return event->state == DOCS_CURRENT && newer != NULL && newer->state == DOCS_WITHDRAWN;
    default: return in_force(&(docs_line){.state = event->state});
    }
}

static bool was_settled_so(const docs_book *book, uint32_t document, const docs_state_set *event) {
    const docs_sheet *sheet = docs_book_sheet(book, document);
    return sheet != NULL && sheet->settled == event->settled && sheet->settled_how + 1 == event->cause;
}

static bool cause_is_known(const docs_book *book, const docs_state_set *event) {
    const docs_paper_agreed *paper = &book->last_paper.paper;
    if (event->cause < DOCS_CAUSE_APPROVED || event->cause > DOCS_CAUSE_AGENT) return true;
    if (paper->settled == event->settled) return paper->how + 1 == event->cause;
    return was_settled_so(book, event->document, event) || was_settled_so(book, event->by_document, event);
}

docs_answer docs_check_state_set(const docs_book *book, const docs_record *wish) {
    const docs_state_set *event = wish->event;
    const docs_line *line = docs_book_line(book, event->document);
    docs_answer answer = DOCS_ALLOWED;
    if (line == NULL) return DOCS_NOT_THERE;
    if (event->version != line->version) return DOCS_NEWER_VERSION;
    if (event->before != line->state) return DOCS_STATE_FORBIDS;
    if (only_an_owner(line, line->kind, event->author_kind)) return DOCS_OWNER_DECIDES;
    if (!cause_is_known(book, event)) return DOCS_FIELDS_CONTRADICT;
    if (event->state == DOCS_REPLACED) answer = check_replaced(book, event);
    if (answer != DOCS_ALLOWED) return answer;
    return may_become(book, line, event) ? DOCS_ALLOWED : DOCS_STATE_FORBIDS;
}

static uint32_t what_differs(const docs_line *line, const docs_sheet *sheet, const docs_changed *event) {
    uint32_t differs = event->said & DOCS_CHANGED_TITLE;
    if (sheet != NULL) {
        ev_bytes held = {.bytes = sheet->title, .len = sheet->title_bytes};
        differs = 0;
        if (!docs_same_text(held, docs_event_text(&docs_changed_entry, event, DOCS_FIRST_TEXT))) differs = DOCS_CHANGED_TITLE;
    }
    if (line->project != event->project) differs |= DOCS_CHANGED_PROJECT;
    if (line->kind != event->kind) differs |= DOCS_CHANGED_KIND;
    if (line->class != event->class) differs |= DOCS_CHANGED_CLASS;
    return differs;
}

docs_answer docs_check_changed(const docs_book *book, const docs_record *wish) {
    const docs_changed *event = wish->event;
    const docs_line *line = docs_book_line(book, event->document);
    const docs_sheet *sheet = docs_book_sheet(book, event->document);
    bool wants_title = sheet != NULL || (event->said & DOCS_CHANGED_TITLE) != 0;
    uint32_t differs;
    if (line == NULL) return DOCS_NOT_THERE;
    if (only_an_owner(line, event->kind, event->author_kind)) return DOCS_OWNER_DECIDES;
    if (line->class == DOCS_FOR_OWNER && event->class == DOCS_FOR_TEAM && event->author_kind != DOCS_BY_OWNER) return DOCS_OWNER_DECIDES;
    if (wants_title != (event->title_bytes != 0)) return DOCS_FIELDS_CONTRADICT;
    differs = what_differs(line, sheet, event);
    if (differs == 0) return DOCS_NOTHING_NEW;
    return (differs | event->said) == event->said ? DOCS_ALLOWED : DOCS_FIELDS_CONTRADICT;
}

docs_answer docs_check_linked(const docs_book *book, const docs_record *wish) {
    const docs_linked *event = wish->event;
    uint32_t place;
    uint32_t makers;
    if (docs_book_line(book, event->document) == NULL) return DOCS_NOT_THERE;
    if (docs_book_sheet(book, event->document) == NULL) return DOCS_HAS_LEFT;
    if (event->target_kind == DOCS_TARGET_DOCUMENT && docs_book_line(book, event->target_number) == NULL) return DOCS_OTHER_NOT_THERE;
    place = docs_find_link(book, event);
    makers = place == DOCS_NO_PLACE ? 0 : book->links[place].makers;
    if ((makers >> event->made_by & 1u) == event->is_on) return DOCS_NOTHING_NEW;
    if (place != DOCS_NO_PLACE) return DOCS_ALLOWED;
    if (book->counts.links >= docs_room(book->limits.links, DOCS_BOOK_LINKS)) return DOCS_LINKS_ARE_FULL;
    return docs_has_target_room(book, event) ? DOCS_ALLOWED : DOCS_TARGETS_ARE_FULL;
}
