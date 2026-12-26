#include <string.h>

#include "systems/access/work/access_view/src/access_view_glue.h"

bool access_view_answers_act(const access_view_pending *pending, const ev_head *head, const acts_asked *event) {
    if (pending->call == 0u) return false;
    if (event->asking_part != ACTS_PART_PEOPLE && event->asking_part != ACTS_PART_KEYS) return false;
    return head->cause == pending->call || (pending->middle != 0u && head->cause == pending->middle);
}

bool access_view_answers_look(const access_view_pending *pending, const looks_noted *event) {
    return pending->middle != 0u && event->asked == pending->middle;
}

void access_view_pending_on_access_answered(access_view_pending *state, const ev_head *head, const access_answered *event) {
    if (event->outcome == ACCESS_WAITS) {
        *state = (access_view_pending){.conn = event->call.ticket.conn, .call = head->cause, .middle = 0};
        return;
    }
    *state = (access_view_pending){0};
}

void access_view_pending_on_opener_asked(access_view_pending *state, const ev_head *head, const keyring_opener_asked *event) {
    (void)event;
    if (state->call != 0u && head->cause == state->call) state->middle = head->seq;
}

void access_view_pending_on_looks_asked(access_view_pending *state, const ev_head *head, const looks_asked *event) {
    (void)event;
    if (state->call != 0u && head->cause == state->call) state->middle = head->seq;
}

void access_view_pending_on_acts_asked(access_view_pending *state, const ev_head *head, const acts_asked *event) {
    if (access_view_answers_act(state, head, event)) *state = (access_view_pending){0};
}

void access_view_pending_on_looks_noted(access_view_pending *state, const ev_head *head, const looks_noted *event) {
    (void)head;
    if (access_view_answers_look(state, event)) *state = (access_view_pending){0};
}

void access_view_taken_on_acts_accepted(access_view_taken *state, const ev_head *head, const acts_accepted *event) {
    uint32_t count = access_view_cut(state->count, ACCESS_VIEW_TAKEN_MOST);
    (void)head;
    if (event->kind != ACTS_INTO_TEAM) return;
    for (uint32_t index = 0; index < count; index++) {
        if (state->rows[index].reference != event->reference) continue;
        state->rows[index].act = event->act;
        state->rows[index].by_person = event->person;
        state->rows[index].reserved = 0;
        return;
    }
    if (count >= ACCESS_VIEW_TAKEN_MOST) {
        memmove(&state->rows[0], &state->rows[1], (ACCESS_VIEW_TAKEN_MOST - 1u) * sizeof state->rows[0]);
        count = ACCESS_VIEW_TAKEN_MOST - 1u;
    }
    state->rows[count] = (access_view_took){.act = event->act, .reference = event->reference, .by_person = event->person};
    state->count = count + 1u;
}

void access_view_taken_on_team_left(access_view_taken *state, const ev_head *head, const people_team_left *event) {
    uint32_t count = access_view_cut(state->count, ACCESS_VIEW_TAKEN_MOST);
    uint64_t reference = access_view_team_ref(event->person, event->project);
    (void)head;
    for (uint32_t index = 0; index < count; index++) {
        if (state->rows[index].reference != reference) continue;
        count--;
        state->rows[index] = state->rows[count];
        memset(&state->rows[count], 0, sizeof state->rows[count]);
        state->count = count;
        return;
    }
}
