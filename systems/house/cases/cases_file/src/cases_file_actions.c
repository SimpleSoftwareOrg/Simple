#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_file/src/cases_file_glue.h"

static void shift(uint32_t *start, uint32_t bytes_held, uint32_t end, uint32_t bytes) {
    if (bytes_held > 0u && *start >= end) *start -= bytes;
}

static void actions_shift(cases_actions *state, uint32_t end, uint32_t bytes) {
    uint32_t actions = cases_file_bounded(state->action_count, CASES_FILE_ACTIONS);
    uint32_t outcomes = cases_file_bounded(state->outcome_count, CASES_FILE_OUTCOMES);
    for (uint32_t index = 0; index < actions; index++) {
        cases_file_action *row = &state->actions[index];
        shift(&row->what_start, row->what_bytes, end, bytes);
        shift(&row->result_start, row->result_bytes, end, bytes);
    }
    for (uint32_t index = 0; index < outcomes; index++) {
        cases_file_outcome *row = &state->outcomes[index];
        shift(&row->start, (uint32_t)row->authority_bytes + row->reference_bytes, end, bytes);
    }
}

void cases_file_actions_cut(cases_actions *state, uint32_t start, uint32_t bytes) {
    cases_file_pool pool = {.bytes = state->pool, .used = &state->used, .most = CASES_FILE_ACTION_POOL};
    if (bytes == 0u || !cases_file_slice_holds(state->used, CASES_FILE_ACTION_POOL, start, bytes)) return;
    cases_file_cut(&pool, start, bytes);
    actions_shift(state, start + bytes, bytes);
}

static uint32_t put(cases_actions *state, ev_bytes text) {
    cases_file_pool pool = {.bytes = state->pool, .used = &state->used, .most = CASES_FILE_ACTION_POOL};
    return cases_file_put(&pool, text.bytes, text.len);
}

static bool action_holds(const cases_action_set *event, ev_bytes tail) {
    if (event->case_id == 0u || event->action == 0u || event->editor == 0u) return false;
    if (event->due != 0 && !cases_file_day_holds(event->due)) return false;
    return event->what_bytes >= 1u && event->what_bytes <= CASES_WHAT_MAX && cases_file_tail_holds(tail, event->what_bytes);
}

static cases_file_action *action_for(cases_actions *state, const cases_action_set *event, uint32_t bytes) {
    uint32_t count = cases_file_bounded(state->action_count, CASES_FILE_ACTIONS);
    uint32_t index = cases_file_action_index(state, event->case_id, event->action);
    const cases_file_action *found = index < count ? &state->actions[index] : NULL;
    uint32_t held = found == NULL ? 0u : found->what_bytes;
    if (cases_file_action_room(state, found == NULL ? 0u : found->what_start, held) < bytes) return NULL;
    if (index < count) return &state->actions[index];
    if (count >= CASES_FILE_ACTIONS) return NULL;
    memset(&state->actions[count], 0, sizeof state->actions[count]);
    state->actions[count].case_id = event->case_id;
    state->actions[count].action = event->action;
    state->action_count = count + 1u;
    return &state->actions[count];
}

void cases_file_actions_on_action_set(cases_actions *state, const ev_head *head, const cases_action_set *event, ev_bytes tail) {
    cases_file_action *row = action_holds(event, tail) ? action_for(state, event, tail.len) : NULL;
    (void)head;
    if (row == NULL) {
        cases_file_dropped(&state->dropped);
        return;
    }
    cases_file_actions_cut(state, row->what_start, row->what_bytes);
    row->what_bytes = 0;
    row->what_start = put(state, tail);
    row->what_bytes = event->what_bytes;
    row->assignee = event->assignee;
    row->editor = event->editor;
    row->due = event->due;
}

static bool done_holds(const cases_action_done *event, ev_bytes tail) {
    if (event->case_id == 0u || event->action == 0u || event->editor == 0u || event->done > 1u) return false;
    return event->result_bytes <= CASES_RESULT_MAX && cases_file_tail_holds(tail, event->result_bytes);
}

void cases_file_actions_on_action_done(cases_actions *state, const ev_head *head, const cases_action_done *event, ev_bytes tail) {
    uint32_t index = cases_file_action_index(state, event->case_id, event->action);
    cases_file_action *row = index < CASES_FILE_ACTIONS ? &state->actions[index] : NULL;
    (void)head;
    if (row == NULL || !done_holds(event, tail) || cases_file_action_room(state, row->result_start, row->result_bytes) < tail.len) {
        cases_file_dropped(&state->dropped);
        return;
    }
    cases_file_actions_cut(state, row->result_start, row->result_bytes);
    row->result_bytes = 0;
    row->result_start = put(state, tail);
    row->result_bytes = event->result_bytes;
    row->done = event->done;
    row->editor = event->editor;
}
