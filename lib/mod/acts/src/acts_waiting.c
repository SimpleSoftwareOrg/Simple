#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/acts/src/acts_glue.h"
#include "lib/mod/acts/src/acts_inner.h"

const acts_open *acts_first_over(const acts_waiting *waiting, int64_t now_us) {
    for (uint32_t index = 0; index < acts_held(waiting); index++) {
        if (acts_over(&waiting->rows[index], now_us)) return &waiting->rows[index];
    }
    return NULL;
}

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

static void drop_over(acts_waiting *waiting, int64_t now_us) {
    const acts_open *row = acts_first_over(waiting, now_us);
    while (row != NULL) {
        acts_drop(waiting, row->act);
        row = acts_first_over(waiting, now_us);
    }
}

static void write_row(acts_open *row, const ev_head *head, const acts_asked *event, ev_bytes tail) {
    memset(row, 0, sizeof *row);
    row->act = head->seq;
    row->until_us = acts_end_asked(event, head->time_us);
    row->reference = event->reference;
    memcpy(row->subject_digest, event->subject_digest, sizeof row->subject_digest);
    row->asker = event->asker;
    row->whose = event->whose;
    row->kind = event->kind;
    row->text_bytes = event->text_bytes;
    row->scope_bytes = core_at_most_u8(event->scope_bytes, ACTS_SCOPE_MOST);
    row->asker_class = event->asker_class;
    row->asking_part = event->asking_part;
    memcpy(row->text, tail.bytes, event->text_bytes);
    memcpy(row->scope, tail.bytes + event->text_bytes, event->scope_bytes);
}

void acts_waiting_on_asked(acts_waiting *state, const ev_head *head, const acts_asked *event, ev_bytes tail) {
    if (acts_may_ask(state, event, head->time_us) != ACTS_IS_NEW || !texts_fit(event, tail)) return;
    drop_over(state, head->time_us);
    write_row(&state->rows[state->count], head, event, tail);
    state->count++;
}

static bool same_act(const acts_open *row, uint64_t reference, uint8_t asking_part) {
    return row != NULL && row->reference == reference && row->asking_part == asking_part;
}

void acts_waiting_on_accepted(acts_waiting *state, const ev_head *head, const acts_accepted *event) {
    const acts_open *found = acts_of(state, event->act);
    acts_open *row;
    if (!same_act(found, event->reference, event->asking_part) || found->person != 0u) return;
    row = &state->rows[found - state->rows];
    row->person = event->person;
    row->agreed_us = head->time_us;
    row->until_us = event->until_us;
}

void acts_waiting_on_ended(acts_waiting *state, const ev_head *head, const acts_ended *event) {
    const acts_open *row = acts_of(state, event->act);
    (void)head;
    if (same_act(row, event->reference, event->asking_part)) acts_drop(state, event->act);
}
