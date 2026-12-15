#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/house/cases/cases_file/src/cases_file_glue.h"

static bool texts_hold(const cases_person_set *event) {
    if (event->alias_bytes < 1u || event->alias_bytes > CASES_ALIAS_MAX) return false;
    return event->description_bytes <= CASES_PROFILE_DESCRIPTION_MAX && event->contacts_bytes <= CASES_CONTACTS_MAX;
}

static bool person_holds(const cases_person_set *event, ev_bytes tail) {
    uint32_t bytes = (uint32_t)event->alias_bytes + event->description_bytes + event->contacts_bytes;
    if (event->profile == 0u || event->editor == 0u || event->photo_count > CASES_PHOTOS) return false;
    return texts_hold(event) && cases_file_tail_holds(tail, bytes);
}

static void people_shift(cases_people *state, uint32_t end, uint32_t bytes) {
    uint32_t count = cases_file_bounded(state->count, CASES_FILE_PROFILES);
    for (uint32_t index = 0; index < count; index++) {
        cases_file_profile *row = &state->profiles[index];
        if (cases_file_profile_bytes(row) > 0u && row->start >= end) row->start -= bytes;
    }
}

static void people_cut(cases_people *state, cases_file_profile *row) {
    cases_file_pool pool = {.bytes = state->pool, .used = &state->used, .most = CASES_FILE_PEOPLE_POOL};
    uint32_t bytes = cases_file_profile_bytes(row);
    bool holds = cases_file_slice_holds(state->used, CASES_FILE_PEOPLE_POOL, row->start, bytes);
    row->alias_bytes = 0;
    row->description_bytes = 0;
    row->contacts_bytes = 0;
    if (bytes == 0u || !holds) return;
    cases_file_cut(&pool, row->start, bytes);
    people_shift(state, row->start + bytes, bytes);
}

static cases_file_profile *profile_for(cases_people *state, uint32_t profile) {
    uint32_t count = cases_file_bounded(state->count, CASES_FILE_PROFILES);
    uint32_t index = cases_file_profile_index(state, profile);
    if (index < count) return &state->profiles[index];
    if (count >= CASES_FILE_PROFILES) return NULL;
    memset(&state->profiles[count], 0, sizeof state->profiles[count]);
    state->profiles[count].profile = profile;
    state->count = count + 1u;
    return &state->profiles[count];
}

void cases_file_people_on_person_set(cases_people *state, const ev_head *head, const cases_person_set *event, ev_bytes tail) {
    cases_file_pool pool = {.bytes = state->pool, .used = &state->used, .most = CASES_FILE_PEOPLE_POOL};
    cases_file_profile *row = NULL;
    (void)head;
    if (person_holds(event, tail) && tail.len <= cases_file_people_room(state, event->profile)) row = profile_for(state, event->profile);
    if (row == NULL || row->erased != 0u) {
        cases_file_dropped(&state->dropped);
        return;
    }
    people_cut(state, row);
    row->start = cases_file_put(&pool, tail.bytes, tail.len);
    row->alias_bytes = event->alias_bytes;
    row->description_bytes = event->description_bytes;
    row->contacts_bytes = event->contacts_bytes;
}

static void drop_link(cases_people *state, uint32_t index) {
    uint32_t count = cases_file_bounded(state->link_count, CASES_FILE_LINKS);
    if (index >= count) return;
    memmove(&state->links[index], &state->links[index + 1u], (count - index - 1u) * sizeof state->links[0]);
    memset(&state->links[count - 1u], 0, sizeof state->links[0]);
    state->link_count = count - 1u;
}

static bool link_room(const cases_people *state, uint32_t profile) {
    if (cases_file_bounded(state->link_count, CASES_FILE_LINKS) >= CASES_FILE_LINKS) return false;
    return cases_file_profile_links(state, profile) < CASES_FILE_PROFILE_CASES;
}

void cases_file_people_on_person_role(cases_people *state, const ev_head *head, const cases_person_role *event) {
    uint32_t count = cases_file_bounded(state->link_count, CASES_FILE_LINKS);
    uint32_t index = cases_file_link_index(state, event->case_id, event->profile);
    (void)head;
    if (event->case_id == 0u || event->profile == 0u || event->role > CASES_ROLE_STAFF) {
        cases_file_dropped(&state->dropped);
    } else if (event->role == CASES_ROLE_NONE) {
        drop_link(state, index);
    } else if (index < count) {
        state->links[index].role = event->role;
    } else if (!link_room(state, event->profile)) {
        cases_file_dropped(&state->dropped);
    } else {
        state->links[count] = (cases_file_link){.case_id = event->case_id, .profile = event->profile, .role = event->role};
        state->link_count = count + 1u;
    }
}

static uint32_t pair_index(const cases_people *state, const cases_file_pair *pair) {
    uint32_t count = cases_file_bounded(state->pair_count, CASES_FILE_PAIRS);
    for (uint32_t index = 0; index < count; index++) {
        if (state->pairs[index].case_id == pair->case_id && state->pairs[index].other == pair->other) return index;
    }
    return CASES_FILE_PAIRS;
}

static void drop_pair(cases_people *state, uint32_t index) {
    uint32_t count = cases_file_bounded(state->pair_count, CASES_FILE_PAIRS);
    if (index >= count) return;
    memmove(&state->pairs[index], &state->pairs[index + 1u], (count - index - 1u) * sizeof state->pairs[0]);
    memset(&state->pairs[count - 1u], 0, sizeof state->pairs[0]);
    state->pair_count = count - 1u;
}

static cases_file_pair pair_of(const cases_related *event) {
    if (event->case_id < event->other) return (cases_file_pair){.case_id = event->case_id, .other = event->other};
    return (cases_file_pair){.case_id = event->other, .other = event->case_id};
}

void cases_file_people_on_related(cases_people *state, const ev_head *head, const cases_related *event) {
    uint32_t count = cases_file_bounded(state->pair_count, CASES_FILE_PAIRS);
    cases_file_pair pair = pair_of(event);
    uint32_t index = pair_index(state, &pair);
    (void)head;
    if (pair.case_id == 0u || pair.case_id == pair.other || event->related > 1u) {
        cases_file_dropped(&state->dropped);
    } else if (event->related == 0u) {
        drop_pair(state, index);
    } else if (index < count) {
        return;
    } else if (count >= CASES_FILE_PAIRS) {
        cases_file_dropped(&state->dropped);
    } else {
        state->pairs[count] = pair;
        state->pair_count = count + 1u;
    }
}

void cases_file_people_on_erased(cases_people *state, const ev_head *head, const cases_erased *event, ev_bytes tail) {
    uint32_t index = cases_file_profile_index(state, event->target);
    (void)head;
    (void)tail;
    if (event->target_kind != CASES_TARGET_PROFILE || index >= cases_file_bounded(state->count, CASES_FILE_PROFILES)) return;
    people_cut(state, &state->profiles[index]);
    state->profiles[index].erased = 1;
}
