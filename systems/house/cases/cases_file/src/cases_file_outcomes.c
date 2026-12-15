#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_file/src/cases_file_glue.h"

static bool scope_holds(uint8_t scope, uint8_t series_count) {
    if (scope == CASES_BAN_ALL) return series_count == 0u;
    return scope == CASES_BAN_SERIES && series_count >= 1u && series_count <= CASES_SERIES;
}

bool cases_file_ban_holds(const cases_file_outcome *found) {
    if (found->outcome != CASES_OUTCOME_BANNED || !scope_holds(found->ban_scope, found->series_count)) return false;
    return cases_file_day_holds(found->ban_from) && cases_file_day_holds(found->ban_to) && found->ban_from <= found->ban_to;
}

static bool texts_hold(const cases_outcome_set *event, ev_bytes tail) {
    if (event->authority_bytes > CASES_AUTHORITY_MAX || event->reference_bytes > CASES_REFERENCE_MAX) return false;
    return cases_file_tail_holds(tail, (uint32_t)event->authority_bytes + event->reference_bytes);
}

static bool outcome_holds(const cases_outcome_set *event, ev_bytes tail) {
    if (event->case_id == 0u || event->profile == 0u || event->editor == 0u) return false;
    if (event->outcome > CASES_OUTCOME_REPORTED || (event->day != 0 && !cases_file_day_holds(event->day))) return false;
    return texts_hold(event, tail);
}

static void put_ban(cases_file_outcome *row, const cases_outcome_set *event) {
    row->ban_from = event->ban_from;
    row->ban_to = event->ban_to;
    row->ban_scope = event->ban_scope;
    row->series_count = event->series_count;
    memcpy(row->series, event->series, sizeof row->series);
    if (cases_file_ban_holds(row)) return;
    row->ban_from = 0;
    row->ban_to = 0;
    row->ban_scope = CASES_BAN_NONE;
    row->series_count = 0;
    memset(row->series, 0, sizeof row->series);
}

static cases_file_outcome *outcome_for(cases_actions *state, const cases_outcome_set *event, uint32_t bytes) {
    uint32_t count = cases_file_bounded(state->outcome_count, CASES_FILE_OUTCOMES);
    uint32_t index = cases_file_outcome_index(state, event->case_id, event->profile);
    const cases_file_outcome *found = index < count ? &state->outcomes[index] : NULL;
    uint32_t held = found == NULL ? 0u : (uint32_t)found->authority_bytes + found->reference_bytes;
    if (cases_file_action_room(state, found == NULL ? 0u : found->start, held) < bytes) return NULL;
    if (index < count) return &state->outcomes[index];
    if (count >= CASES_FILE_OUTCOMES) return NULL;
    memset(&state->outcomes[count], 0, sizeof state->outcomes[count]);
    state->outcomes[count].case_id = event->case_id;
    state->outcomes[count].profile = event->profile;
    state->outcome_count = count + 1u;
    return &state->outcomes[count];
}

void cases_file_actions_on_outcome_set(cases_actions *state, const ev_head *head, const cases_outcome_set *event, ev_bytes tail) {
    cases_file_pool pool = {.bytes = state->pool, .used = &state->used, .most = CASES_FILE_ACTION_POOL};
    cases_file_outcome *row = outcome_holds(event, tail) ? outcome_for(state, event, tail.len) : NULL;
    (void)head;
    if (row == NULL) {
        cases_file_dropped(&state->dropped);
        return;
    }
    cases_file_actions_cut(state, row->start, (uint32_t)row->authority_bytes + row->reference_bytes);
    row->authority_bytes = 0;
    row->reference_bytes = 0;
    row->start = cases_file_put(&pool, tail.bytes, tail.len);
    row->authority_bytes = event->authority_bytes;
    row->reference_bytes = event->reference_bytes;
    row->editor = event->editor;
    row->day = event->day;
    row->outcome = event->outcome;
    put_ban(row, event);
}
