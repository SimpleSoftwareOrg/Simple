#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/src/cases_file_glue.h"
#include "systems/house/cases/cases_keep/cases_keep.h"

enum { ID_SHIFT = 32, ID_TRIES = 16 };

static const uint64_t profile_salt = 0x70726f66696c6573u;

uint32_t cases_file_profile_bytes(const cases_file_profile *row) {
    return (uint32_t)row->alias_bytes + row->description_bytes + row->contacts_bytes;
}

uint32_t cases_file_profile_index(const cases_people *people, uint32_t profile) {
    uint32_t count = cases_file_bounded(people->count, CASES_FILE_PROFILES);
    for (uint32_t index = 0; index < count; index++) {
        if (people->profiles[index].profile == profile) return index;
    }
    return CASES_FILE_PROFILES;
}

const cases_file_profile *cases_file_profile_of(const cases_people *people, uint32_t profile) {
    uint32_t index = 0;
    if (people == NULL || profile == 0u) return NULL;
    index = cases_file_profile_index(people, profile);
    return index < CASES_FILE_PROFILES ? &people->profiles[index] : NULL;
}

bool cases_file_person_texts_of(const cases_people *people, const cases_file_profile *found, cases_file_person_texts *texts) {
    uint32_t bytes = cases_file_profile_bytes(found);
    const char *start = people->pool + found->start;
    if (found->erased != 0u || found->alias_bytes == 0u) return false;
    if (!cases_file_slice_holds(people->used, CASES_FILE_PEOPLE_POOL, found->start, bytes)) return false;
    texts->alias = (core_str_t){start, found->alias_bytes};
    texts->description = (core_str_t){start + found->alias_bytes, found->description_bytes};
    texts->contacts = (core_str_t){start + found->alias_bytes + found->description_bytes, found->contacts_bytes};
    return true;
}

uint32_t cases_file_people_room(const cases_people *people, uint32_t profile) {
    const cases_file_profile *found = cases_file_profile_of(people, profile);
    uint32_t room = 0;
    if (people->used > CASES_FILE_PEOPLE_POOL || (found != NULL && found->erased != 0u)) return 0;
    if (found == NULL && cases_file_bounded(people->count, CASES_FILE_PROFILES) >= CASES_FILE_PROFILES) return 0;
    room = CASES_FILE_PEOPLE_POOL - people->used;
    if (found == NULL) return room;
    if (cases_file_slice_holds(people->used, CASES_FILE_PEOPLE_POOL, found->start, cases_file_profile_bytes(found))) {
        room += cases_file_profile_bytes(found);
    }
    return room;
}

uint32_t cases_file_new_profile(const cases_people *people, uint64_t salt) {
    uint64_t value = salt ^ profile_salt;
    for (uint32_t tries = 0; tries < ID_TRIES; tries++) {
        uint32_t candidate = 0;
        value = cases_keep_mix(value);
        candidate = (value >> ID_SHIFT) & UINT32_MAX;
        if (candidate != 0u && cases_file_profile_of(people, candidate) == NULL) return candidate;
    }
    return 0;
}

uint32_t cases_file_link_index(const cases_people *people, uint32_t case_id, uint32_t profile) {
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    for (uint32_t index = 0; index < count; index++) {
        if (people->links[index].case_id == case_id && people->links[index].profile == profile) return index;
    }
    return CASES_FILE_LINKS;
}

const cases_file_link *cases_file_link_of(const cases_people *people, uint32_t case_id, uint32_t profile) {
    uint32_t index = cases_file_link_index(people, case_id, profile);
    return index < CASES_FILE_LINKS ? &people->links[index] : NULL;
}

uint32_t cases_file_profile_links(const cases_people *people, uint32_t profile) {
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    uint32_t held = 0;
    for (uint32_t index = 0; index < count; index++) {
        if (people->links[index].profile == profile) held++;
    }
    return held;
}

bool cases_file_profile_kept(const cases_people *people, uint32_t profile) {
    const cases_file_profile *found = cases_file_profile_of(people, profile);
    return found != NULL && found->erased == 0u;
}

bool cases_file_profile_erased(const cases_people *people, uint32_t profile) {
    const cases_file_profile *found = cases_file_profile_of(people, profile);
    return found != NULL && found->erased != 0u;
}

uint32_t cases_file_erased_links(const cases_people *people, uint32_t case_id) {
    uint32_t count = cases_file_bounded(people->link_count, CASES_FILE_LINKS);
    uint32_t erased = 0;
    for (uint32_t index = 0; index < count; index++) {
        const cases_file_link *link = &people->links[index];
        if (link->case_id == case_id && cases_file_profile_erased(people, link->profile)) erased++;
    }
    return erased;
}

bool cases_file_related(const cases_people *people, uint32_t case_id, uint32_t other) {
    uint32_t count = cases_file_bounded(people->pair_count, CASES_FILE_PAIRS);
    uint32_t low = case_id < other ? case_id : other;
    uint32_t high = case_id < other ? other : case_id;
    for (uint32_t index = 0; index < count; index++) {
        if (people->pairs[index].case_id == low && people->pairs[index].other == high) return true;
    }
    return false;
}
