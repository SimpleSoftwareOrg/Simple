#include <string.h>

#include "lib/mod/line/catalog/linebook_book.h"

const linebook_row *linebook_row_of(const linebook_place *place, uint64_t number) {
    if (number == 0 || number > place->went || number + LINE_WAITING_MOST <= place->went) return NULL;
    return &place->rows[number % LINE_WAITING_MOST];
}

static uint8_t judge(const linebook_place *place, uint64_t number) {
    if (number != place->went + 1u) return LINE_REFUSED_NUMBER;
    return number - place->taken > LINE_WAITING_MOST ? LINE_REFUSED_FULL : 0;
}

void linebook_lines_on_opened(linebook_state *state, const ev_head *head, const line_opened *event) {
    linebook_place *place = &state->places[event->connection - 1u];
    uint64_t gone = place->went > LINE_WAITING_MOST ? place->went - LINE_WAITING_MOST : 0;
    uint64_t arrived = event->heard > gone ? event->heard : gone;
    (void)head;
    place->opened++;
    if (arrived < place->taken) place->taken = arrived;
}

void linebook_lines_on_in(linebook_state *state, const ev_head *head, const line_text *event, ev_bytes tail) {
    (void)head;
    (void)tail;
    state->places[event->connection - 1u].came = event->number;
}

void linebook_lines_on_out(linebook_state *state, const ev_head *head, const line_text *event, ev_bytes tail) {
    linebook_place *place = &state->places[event->connection - 1u];
    linebook_row *row = &place->rows[event->number % LINE_WAITING_MOST];
    uint8_t refused = judge(place, event->number);
    (void)head;
    if (refused != 0) {
        if (place->refused != 0) return;
        place->refused = refused;
        place->faults++;
        return;
    }
    row->length = tail.len;
    memcpy(row->text, tail.bytes, tail.len);
    place->went = event->number;
}

void linebook_lines_on_taken(linebook_state *state, const ev_head *head, const line_taken *event) {
    (void)head;
    state->places[event->connection - 1u].taken = event->number;
}

void linebook_lines_on_refused(linebook_state *state, const ev_head *head, const line_refused *event) {
    (void)head;
    state->places[event->connection - 1u].refused = 0;
}
