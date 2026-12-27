#include <string.h>

#include "lib/mod/relbook/catalog/src/relbook_inner.h"

enum { LAST_SWITCH = 8 };

bool relbook_held(const relbook_book *book, uint32_t project) {
    if (book->frozen != 0u) return true;
    for (uint32_t place = 0; place < RELBOOK_PROJECTS; place++) {
        if (book->projects[place].project == project) return book->projects[place].reasons != 0u;
    }
    return false;
}

static bool is_allowed(const release_frozen *event) {
    return event->reason != RELEASE_FROZEN_BY_PERSON || event->person != 0u;
}

bool relbook_may_freeze(const relbook_book *book, const release_frozen *event) {
    if (!is_allowed(event)) return false;
    return event->project == 0u || event->is_on == 0u || relbook_project_room(book, event->project);
}

static uint8_t switch_of(uint8_t reason) {
    return reason < LAST_SWITCH ? (1u << reason) & UINT8_MAX : 1u;
}

static uint8_t switched(uint8_t reasons, const release_frozen *event) {
    uint8_t bit = switch_of(event->reason);
    return (event->is_on != 0u ? reasons | bit : reasons & ~bit) & UINT8_MAX;
}

static void release(relbook_book *book, const release_frozen *event) {
    relbook_project *own = relbook_project_of(book, event->project);
    if (event->project == 0u) book->frozen = switched(book->frozen, event);
    if (own == NULL) return;
    own->reasons = switched(own->reasons, event);
    if (own->reasons == 0u && own->last == 0u) own->project = 0;
}

static bool holds_all(relbook_book *book, const release_frozen *event) {
    relbook_project *own = relbook_take_project(book, event->project);
    if (own == NULL) {
        book->frozen = switched(book->frozen, event);
        return true;
    }
    own->reasons = switched(own->reasons, event);
    return false;
}

static void begin_anew(relbook_row *row) {
    row->asked = RELBOOK_NOT_ASKED;
    if (row->told_step == row->step + 1u) return;
    row->held = 0;
    memset(&row->judged, 0, sizeof row->judged);
}

void relbook_book_on_frozen(relbook_book *book, const ev_head *head, const release_frozen *event) {
    bool all;
    (void)head;
    if (!is_allowed(event)) return;
    if (event->is_on == 0u) {
        release(book, event);
        return;
    }
    all = holds_all(book, event);
    for (uint32_t place = 0; place < book->count; place++) {
        if (all || book->rows[place].project == event->project) begin_anew(&book->rows[place]);
    }
}
