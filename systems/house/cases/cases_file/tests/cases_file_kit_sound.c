#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/tests/cases_file_kit.h"

enum { TAIL_CHECKED = 4096 };

typedef struct kit_pool {
    const char *bytes;
    uint32_t used;
    uint32_t most;
    uint32_t total;
    bool holds;
} kit_pool;

static void take(kit_pool *pool, uint32_t start, uint32_t bytes) {
    if (bytes == 0u) return;
    if (start > pool->used || bytes > pool->used - start) pool->holds = false;
    pool->total += bytes;
}

static bool pool_closed(const kit_pool *pool) {
    uint32_t end = pool->used < pool->most - TAIL_CHECKED ? pool->used + TAIL_CHECKED : pool->most;
    if (!pool->holds || pool->used > pool->most || pool->total != pool->used) return false;
    for (uint32_t place = pool->used; place < end; place++) {
        if (pool->bytes[place] != 0) return false;
    }
    return true;
}

static bool links_sound(const cases_people *people) {
    for (uint32_t index = 0; index < people->link_count; index++) {
        const cases_file_link *link = &people->links[index];
        if (link->case_id == 0u || link->role < CASES_ROLE_SUBJECT || link->role > CASES_ROLE_STAFF) return false;
        if (cases_file_profile_links(people, link->profile) > CASES_FILE_PROFILE_CASES) return false;
    }
    for (uint32_t index = 0; index < people->pair_count; index++) {
        if (people->pairs[index].case_id == 0u || people->pairs[index].case_id >= people->pairs[index].other) return false;
    }
    return true;
}

static bool people_sound(const cases_people *people) {
    kit_pool pool = {.bytes = people->pool, .used = people->used, .most = CASES_FILE_PEOPLE_POOL, .holds = true};
    if (people->count > CASES_FILE_PROFILES || people->link_count > CASES_FILE_LINKS || people->pair_count > CASES_FILE_PAIRS) {
        return false;
    }
    for (uint32_t index = 0; index < people->count; index++) {
        const cases_file_profile *row = &people->profiles[index];
        if (row->erased != 0u && cases_file_profile_bytes(row) != 0u) return false;
        take(&pool, row->start, cases_file_profile_bytes(row));
    }
    return pool_closed(&pool) && links_sound(people);
}

static bool entries_sound(const cases_entries *entries) {
    kit_pool pool = {.bytes = entries->pool, .used = entries->used, .most = CASES_FILE_ENTRY_POOL, .holds = true};
    if (entries->count > CASES_FILE_ENTRIES) return false;
    for (uint32_t index = 0; index < entries->count; index++) {
        take(&pool, entries->entries[index].start, entries->entries[index].text_bytes);
    }
    return pool_closed(&pool);
}

static bool ban_sound(const cases_file_outcome *row) {
    if (cases_file_ban_holds(row)) return true;
    return row->ban_from == 0 && row->ban_to == 0 && row->ban_scope == 0u && row->series_count == 0u;
}

static bool actions_sound(const cases_actions *actions) {
    kit_pool pool = {.bytes = actions->pool, .used = actions->used, .most = CASES_FILE_ACTION_POOL, .holds = true};
    if (actions->action_count > CASES_FILE_ACTIONS || actions->outcome_count > CASES_FILE_OUTCOMES) return false;
    for (uint32_t index = 0; index < actions->action_count; index++) {
        const cases_file_action *row = &actions->actions[index];
        if (row->what_bytes == 0u) return false;
        take(&pool, row->what_start, row->what_bytes);
        take(&pool, row->result_start, row->result_bytes);
    }
    for (uint32_t index = 0; index < actions->outcome_count; index++) {
        const cases_file_outcome *row = &actions->outcomes[index];
        if (!ban_sound(row)) return false;
        take(&pool, row->start, (uint32_t)row->authority_bytes + row->reference_bytes);
    }
    return pool_closed(&pool);
}

bool file_kit_sound(const cases_file_state *state) {
    return people_sound(&state->people) && entries_sound(&state->entries) && actions_sound(&state->actions);
}
