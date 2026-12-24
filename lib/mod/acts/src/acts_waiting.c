#include <string.h>

#include "lib/mod/acts/src/acts_glue.h"
#include "lib/mod/acts/src/acts_inner.h"

void acts_drop(acts_waiting *waiting, uint64_t act) {
    const acts_open *found = acts_of(waiting, act);
    uint32_t last = acts_held(waiting) - 1u;
    if (found == NULL) return;
    acts_open *row = &waiting->rows[found - waiting->rows];
    memmove(row, row + 1, (size_t)(&waiting->rows[last] - row) * sizeof *row);
    memset(&waiting->rows[last], 0, sizeof *row);
    waiting->count = last;
}

static bool texts_fit(const acts_asked *event, ev_bytes tail) {
    if (event->text_bytes > ACTS_TEXT_MOST || event->scope_bytes > ACTS_SCOPE_MOST) return false;
    return tail.bytes != NULL && (uint32_t)event->text_bytes + event->scope_bytes <= tail.len;
}

void acts_waiting_on_asked(acts_waiting *state, const ev_head *head, const acts_asked *event, ev_bytes tail) {
    acts_open *row;
    if (acts_may_ask(state, event, head->time_us) != ACTS_IS_NEW || !texts_fit(event, tail)) return;
    row = &state->rows[state->count];
    memset(row, 0, sizeof *row);
    row->act = head->seq;
    row->until_us = acts_end_asked(event->until_us, head->time_us);
    row->reference = event->reference;
    memcpy(row->subject_digest, event->subject_digest, sizeof row->subject_digest);
    row->asker = event->asker;
    row->whose = event->whose;
    row->kind = event->kind;
    row->text_bytes = event->text_bytes;
    row->scope_bytes = event->scope_bytes & UINT8_MAX;
    row->asker_class = event->asker_class;
    row->asking_part = event->asking_part;
    memcpy(row->text, tail.bytes, event->text_bytes);
    memcpy(row->scope, tail.bytes + event->text_bytes, event->scope_bytes);
    state->count++;
}

void acts_waiting_on_agreed(acts_waiting *state, const ev_head *head, const acts_agreed *event) {
    const acts_open *found = acts_of(state, event->act);
    acts_open *row;
    if (found == NULL || acts_yes_fits(state, event, head->time_us) != ACTS_COUNTS) return;
    row = &state->rows[found - state->rows];
    row->person = event->person;
    row->agreed_us = head->time_us;
}

void acts_waiting_on_ended(acts_waiting *state, const ev_head *head, const acts_ended *event) {
    const acts_open *row = acts_of(state, event->act);
    (void)head;
    if (row == NULL || row->reference != event->reference || row->asking_part != event->asking_part) return;
    acts_drop(state, event->act);
}
