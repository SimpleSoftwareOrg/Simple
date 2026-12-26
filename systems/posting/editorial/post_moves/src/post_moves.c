#include "systems/posting/editorial/post_moves/post_moves.h"

#include <stddef.h>

#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_phase/posting_phase.h"

enum { TEXT_DRAFT = 1, TEXT_APPROVED = 2, TEXT_SETTING = 4, TEXT_OLD = 8, TEXT_ANY = 15 };

enum { EVENT_FINE = 1, EVENT_MOVED = 2, EVENT_HIDDEN = 4, EVENT_BEGUN = 8, EVENT_OVER = 16, EVENT_REMOVED = 32, EVENT_ANY = 63 };

enum { SENDS_NEW = 1, SENDS_CORRECTION = 2, SENDS_BESIDE = 4, SENDS_ANY = 7 };

typedef struct moves_row {
    uint8_t texts;
    uint8_t events;
    uint8_t sends;
    post_moves_step step;
} moves_row;

static const moves_row ROWS[] = {
    {TEXT_DRAFT, EVENT_OVER | EVENT_BEGUN, SENDS_CORRECTION | SENDS_BESIDE, POST_MOVES_REJECT},
    {TEXT_ANY, EVENT_OVER | EVENT_BEGUN, SENDS_CORRECTION | SENDS_BESIDE, POST_MOVES_LEAVE},
    {TEXT_ANY, EVENT_REMOVED | EVENT_OVER | EVENT_BEGUN, SENDS_ANY, POST_MOVES_WITHDRAW},
    {TEXT_DRAFT, EVENT_HIDDEN, SENDS_BESIDE, POST_MOVES_REJECT},
    {TEXT_ANY, EVENT_HIDDEN, SENDS_NEW | SENDS_BESIDE, POST_MOVES_PUBLISH_EVENT},
    {TEXT_ANY, EVENT_FINE | EVENT_MOVED, SENDS_BESIDE, POST_MOVES_REPLACE},
    {TEXT_APPROVED, EVENT_MOVED, SENDS_ANY, POST_MOVES_WRITE_AGAIN},
    {TEXT_ANY, EVENT_MOVED, SENDS_ANY, POST_MOVES_EDIT},
    {TEXT_DRAFT, EVENT_ANY, SENDS_ANY, POST_MOVES_APPROVE},
    {TEXT_APPROVED, EVENT_ANY, SENDS_ANY, POST_MOVES_SCHEDULE},
    {TEXT_SETTING, EVENT_ANY, SENDS_ANY, POST_MOVES_APPROVE}
};

static uint8_t text_of(const posting_content_approval *found, uint8_t post_state) {
    if (post_state == EDITORIAL_POST_DRAFT) return TEXT_DRAFT;
    if (post_state == EDITORIAL_POST_APPROVED_STATE) return TEXT_APPROVED;
    return found->approve_again != 0 ? TEXT_SETTING : TEXT_OLD;
}

bool post_moves_is_online(const posting_content_approval *found) {
    return posting_content_stays_online(found);
}

static uint8_t sends_of(const posting_content_approval *found) {
    if (found->edits_live != 0 || (found->is_live != 0 && found->can_edit != 0)) return SENDS_CORRECTION;
    return post_moves_is_online(found) ? SENDS_BESIDE : SENDS_NEW;
}

static uint8_t event_of(const posting_content_approval *found) {
    switch (found->event_why) {
    case POSTING_APPROVAL_EVENT_GONE:
    case POSTING_APPROVAL_EVENT_CANCELLED: return EVENT_REMOVED;
    case POSTING_APPROVAL_EVENT_OVER: return EVENT_OVER;
    default: break;
    }
    if (found->phase == POSTING_PHASE_OVER) return EVENT_OVER;
    if (found->phase == POSTING_PHASE_BEGUN && sends_of(found) != SENDS_CORRECTION) return EVENT_BEGUN;
    if (found->event_why == POSTING_APPROVAL_EVENT_NOT_PUBLIC) return EVENT_HIDDEN;
    return found->event_why == POSTING_APPROVAL_EVENT_MOVED ? EVENT_MOVED : EVENT_FINE;
}

post_moves_step post_moves_named(const posting_content_approval *found, uint8_t post_state) {
    const uint8_t text = text_of(found, post_state);
    const uint8_t event = event_of(found);
    const uint8_t sends = sends_of(found);
    if (text == TEXT_SETTING && found->route_why == POSTING_APPROVAL_NO_ROUTE) return POST_MOVES_COMPOSE;
    for (size_t index = 0; index < sizeof ROWS / sizeof ROWS[0]; index++) {
        const moves_row *row = &ROWS[index];
        if ((row->texts & text) != 0 && (row->events & event) != 0 && (row->sends & sends) != 0) return row->step;
    }
    return POST_MOVES_EDIT;
}
