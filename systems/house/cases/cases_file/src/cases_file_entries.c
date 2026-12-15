#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/src/cases_file_glue.h"

static bool ids_hold(const cases_entry_added *event) {
    return event->case_id != 0u && event->entry != 0u && event->recorder != 0u;
}

static bool entry_holds(const cases_entry_added *event, ev_bytes tail) {
    if (!ids_hold(event) || event->media_count > CASES_ENTRY_MEDIA) return false;
    if (event->source < CASES_SOURCE_STAFF || event->source > CASES_SOURCE_OTHER) return false;
    return event->text_bytes <= CASES_ENTRY_TEXT_MAX && cases_file_tail_holds(tail, event->text_bytes);
}

static bool entry_room(const cases_entries *state, uint32_t bytes) {
    if (cases_file_bounded(state->count, CASES_FILE_ENTRIES) >= CASES_FILE_ENTRIES) return false;
    return state->used <= CASES_FILE_ENTRY_POOL && bytes <= CASES_FILE_ENTRY_POOL - state->used;
}

void cases_file_entries_on_entry_added(cases_entries *state, const ev_head *head, const cases_entry_added *event, ev_bytes tail) {
    cases_file_pool pool = {.bytes = state->pool, .used = &state->used, .most = CASES_FILE_ENTRY_POOL};
    uint32_t count = cases_file_bounded(state->count, CASES_FILE_ENTRIES);
    (void)head;
    if (!entry_holds(event, tail) || !entry_room(state, tail.len)) {
        cases_file_dropped(&state->dropped);
        return;
    }
    state->entries[count] = (cases_file_entry){.at_us = event->at_us, .case_id = event->case_id, .entry = event->entry,
                                               .recorder = event->recorder, .text_bytes = event->text_bytes,
                                               .source = event->source, .media_count = event->media_count};
    state->entries[count].start = cases_file_put(&pool, tail.bytes, tail.len);
    state->count = count + 1u;
}
