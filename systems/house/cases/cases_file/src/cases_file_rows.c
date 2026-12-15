#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/src/cases_file_glue.h"

uint32_t cases_file_entry_count(const cases_entries *entries, uint32_t case_id) {
    uint32_t count = cases_file_bounded(entries->count, CASES_FILE_ENTRIES);
    uint32_t held = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (entries->entries[index].case_id == case_id) held++;
    }
    return held;
}

core_str_t cases_file_entry_text(const cases_entries *entries, const cases_file_entry *entry) {
    if (!cases_file_slice_holds(entries->used, CASES_FILE_ENTRY_POOL, entry->start, entry->text_bytes)) return (core_str_t){NULL, 0};
    return (core_str_t){entries->pool + entry->start, entry->text_bytes};
}

uint32_t cases_file_action_index(const cases_actions *actions, uint32_t case_id, uint32_t action) {
    uint32_t count = cases_file_bounded(actions->action_count, CASES_FILE_ACTIONS);
    for (uint32_t index = 0; index < count; index++) {
        if (actions->actions[index].case_id == case_id && actions->actions[index].action == action) return index;
    }
    return CASES_FILE_ACTIONS;
}

const cases_file_action *cases_file_action_of(const cases_actions *actions, uint32_t case_id, uint32_t action) {
    uint32_t index = cases_file_action_index(actions, case_id, action);
    return index < CASES_FILE_ACTIONS ? &actions->actions[index] : NULL;
}

uint32_t cases_file_next_action(const cases_actions *actions, uint32_t case_id) {
    uint32_t count = cases_file_bounded(actions->action_count, CASES_FILE_ACTIONS);
    uint32_t last = 0;
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_action *row = &actions->actions[index];
        if (row->case_id == case_id && row->action > last) last = row->action;
    }
    return last < UINT32_MAX ? last + 1u : 0u;
}

static core_str_t slice(const cases_actions *actions, uint32_t start, uint32_t bytes) {
    if (!cases_file_slice_holds(actions->used, CASES_FILE_ACTION_POOL, start, bytes)) return (core_str_t){NULL, 0};
    return (core_str_t){actions->pool + start, bytes};
}

core_str_t cases_file_action_what(const cases_actions *actions, const cases_file_action *found) {
    return slice(actions, found->what_start, found->what_bytes);
}

core_str_t cases_file_action_result(const cases_actions *actions, const cases_file_action *found) {
    return slice(actions, found->result_start, found->result_bytes);
}

uint32_t cases_file_outcome_index(const cases_actions *actions, uint32_t case_id, uint32_t profile) {
    uint32_t count = cases_file_bounded(actions->outcome_count, CASES_FILE_OUTCOMES);
    for (uint32_t index = 0; index < count; index++) {
        if (actions->outcomes[index].case_id == case_id && actions->outcomes[index].profile == profile) return index;
    }
    return CASES_FILE_OUTCOMES;
}

const cases_file_outcome *cases_file_outcome_of(const cases_actions *actions, uint32_t case_id, uint32_t profile) {
    uint32_t index = cases_file_outcome_index(actions, case_id, profile);
    return index < CASES_FILE_OUTCOMES ? &actions->outcomes[index] : NULL;
}

core_str_t cases_file_outcome_text(const cases_actions *actions, const cases_file_outcome *found) {
    return slice(actions, found->start, (uint32_t)found->authority_bytes + found->reference_bytes);
}

uint32_t cases_file_action_room(const cases_actions *actions, uint32_t start, uint32_t bytes) {
    uint32_t room = 0;
    if (actions->used > CASES_FILE_ACTION_POOL) return 0;
    room = CASES_FILE_ACTION_POOL - actions->used;
    if (bytes > 0u && cases_file_slice_holds(actions->used, CASES_FILE_ACTION_POOL, start, bytes)) room += bytes;
    return room;
}
