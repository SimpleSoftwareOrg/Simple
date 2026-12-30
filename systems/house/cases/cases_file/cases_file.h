#ifndef SYSTEMS_HOUSE_CASES_CASES_FILE_CASES_FILE_H
#define SYSTEMS_HOUSE_CASES_CASES_FILE_CASES_FILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/house/cases/catalog/cases_catalog.h"

enum {
    CASES_FILE_PROFILES = 512,
    CASES_FILE_LINKS = 1024,
    CASES_FILE_PROFILE_CASES = 32,
    CASES_FILE_PAIRS = 256,
    CASES_FILE_PEOPLE_POOL = 65536,
    CASES_FILE_ENTRIES = 1024,
    CASES_FILE_ENTRY_POOL = 131072,
    CASES_FILE_ACTIONS = 512,
    CASES_FILE_OUTCOMES = 256,
    CASES_FILE_ACTION_POOL = 32768
};

enum {
    CASES_FILE_PROFILE_BYTES = 16,
    CASES_FILE_LINK_BYTES = 12,
    CASES_FILE_PAIR_BYTES = 8,
    CASES_FILE_PEOPLE_BYTES = 88088,
    CASES_FILE_ENTRY_BYTES = 32,
    CASES_FILE_ENTRIES_BYTES = 163856,
    CASES_FILE_ACTION_BYTES = 36,
    CASES_FILE_OUTCOME_BYTES = 104,
    CASES_FILE_ACTIONS_BYTES = 77840,
    CASES_FILE_STATE_BYTES = 329784
};

typedef struct cases_file_profile {
    uint32_t profile;
    uint32_t start;
    uint16_t alias_bytes;
    uint16_t description_bytes;
    uint16_t contacts_bytes;
    uint8_t erased;
    uint8_t reserved;
} cases_file_profile;

typedef struct cases_file_link {
    uint32_t case_id;
    uint32_t profile;
    uint8_t role;
    uint8_t reserved[3];
} cases_file_link;

typedef struct cases_file_pair {
    uint32_t case_id;
    uint32_t other;
} cases_file_pair;

typedef struct cases_people {
    uint32_t count;
    uint32_t link_count;
    uint32_t pair_count;
    uint32_t used;
    uint32_t dropped;
    uint32_t reserved;
    cases_file_profile profiles[CASES_FILE_PROFILES];
    cases_file_link links[CASES_FILE_LINKS];
    cases_file_pair pairs[CASES_FILE_PAIRS];
    char pool[CASES_FILE_PEOPLE_POOL];
} cases_people;

typedef struct cases_file_entry {
    int64_t at_us;
    uint32_t case_id;
    uint32_t entry;
    uint32_t recorder;
    uint32_t start;
    uint16_t text_bytes;
    uint8_t source;
    uint8_t media_count;
    uint32_t reserved;
} cases_file_entry;

typedef struct cases_entries {
    uint32_t count;
    uint32_t used;
    uint32_t dropped;
    uint32_t reserved;
    cases_file_entry entries[CASES_FILE_ENTRIES];
    char pool[CASES_FILE_ENTRY_POOL];
} cases_entries;

typedef struct cases_file_action {
    uint32_t case_id;
    uint32_t action;
    uint32_t assignee;
    uint32_t editor;
    int32_t due;
    uint32_t what_start;
    uint32_t result_start;
    uint16_t what_bytes;
    uint16_t result_bytes;
    uint8_t done;
    uint8_t reserved[3];
} cases_file_action;

typedef struct cases_file_outcome {
    uint32_t case_id;
    uint32_t profile;
    uint32_t editor;
    int32_t ban_from;
    int32_t ban_to;
    int32_t day;
    uint32_t start;
    uint16_t authority_bytes;
    uint16_t reference_bytes;
    uint8_t outcome;
    uint8_t ban_scope;
    uint8_t series_count;
    uint8_t reserved[5];
    uint8_t series[CASES_SERIES_BYTES];
} cases_file_outcome;

typedef struct cases_actions {
    uint32_t action_count;
    uint32_t outcome_count;
    uint32_t used;
    uint32_t dropped;
    cases_file_action actions[CASES_FILE_ACTIONS];
    cases_file_outcome outcomes[CASES_FILE_OUTCOMES];
    char pool[CASES_FILE_ACTION_POOL];
} cases_actions;

typedef struct cases_file_state {
    cases_people people;
    cases_entries entries;
    cases_actions actions;
} cases_file_state;

typedef struct cases_file_person_texts {
    core_str_t alias;
    core_str_t description;
    core_str_t contacts;
} cases_file_person_texts;

_Static_assert(sizeof(cases_file_profile) == CASES_FILE_PROFILE_BYTES, "a profile row is 16 bytes");
_Static_assert(sizeof(cases_file_link) == CASES_FILE_LINK_BYTES, "a link row is 12 bytes");
_Static_assert(sizeof(cases_file_pair) == CASES_FILE_PAIR_BYTES, "a related pair is 8 bytes");
_Static_assert(sizeof(cases_people) == CASES_FILE_PEOPLE_BYTES, "cases.people is 88,088 bytes");
_Static_assert(sizeof(cases_file_entry) == CASES_FILE_ENTRY_BYTES, "an entry row is 32 bytes");
_Static_assert(sizeof(cases_entries) == CASES_FILE_ENTRIES_BYTES, "cases.entries is 163,856 bytes");
_Static_assert(sizeof(cases_file_action) == CASES_FILE_ACTION_BYTES, "an action row is 36 bytes");
_Static_assert(sizeof(cases_file_outcome) == CASES_FILE_OUTCOME_BYTES, "an outcome row is 104 bytes");
_Static_assert(sizeof(cases_actions) == CASES_FILE_ACTIONS_BYTES, "cases.actions is 77,840 bytes");
_Static_assert(sizeof(cases_file_state) == CASES_FILE_STATE_BYTES, "the case file state is 329,784 bytes");
_Static_assert(offsetof(cases_file_state, entries) % 8 == 0, "cases.entries starts 8-aligned");
_Static_assert(offsetof(cases_file_state, actions) % 8 == 0, "cases.actions starts 8-aligned");

extern const ev_module cases_file_module;

__attribute__((warn_unused_result)) uint32_t cases_file_bounded(uint32_t count, uint32_t most);
__attribute__((warn_unused_result)) uint32_t cases_file_profile_bytes(const cases_file_profile *row);
__attribute__((warn_unused_result)) const cases_file_profile *cases_file_profile_of(const cases_people *people, uint32_t profile);
__attribute__((warn_unused_result)) bool cases_file_person_texts_of(const cases_people *people, const cases_file_profile *found,
                                                                    cases_file_person_texts *texts);
__attribute__((warn_unused_result)) uint32_t cases_file_people_room(const cases_people *people, uint32_t profile);
__attribute__((warn_unused_result)) uint32_t cases_file_new_profile(const cases_people *people, uint64_t salt);
__attribute__((warn_unused_result)) const cases_file_link *cases_file_link_of(const cases_people *people, uint32_t case_id, uint32_t profile);
__attribute__((warn_unused_result)) uint32_t cases_file_profile_links(const cases_people *people, uint32_t profile);
__attribute__((warn_unused_result)) bool cases_file_profile_kept(const cases_people *people, uint32_t profile);
__attribute__((warn_unused_result)) bool cases_file_profile_erased(const cases_people *people, uint32_t profile);
__attribute__((warn_unused_result)) uint32_t cases_file_erased_links(const cases_people *people, uint32_t case_id);
__attribute__((warn_unused_result)) bool cases_file_related(const cases_people *people, uint32_t case_id, uint32_t other);
__attribute__((warn_unused_result)) uint32_t cases_file_entry_count(const cases_entries *entries, uint32_t case_id);
__attribute__((warn_unused_result)) core_str_t cases_file_entry_text(const cases_entries *entries, const cases_file_entry *entry);
__attribute__((warn_unused_result)) const cases_file_action *cases_file_action_of(const cases_actions *actions, uint32_t case_id, uint32_t action);
__attribute__((warn_unused_result)) uint32_t cases_file_next_action(const cases_actions *actions, uint32_t case_id);
__attribute__((warn_unused_result)) core_str_t cases_file_action_what(const cases_actions *actions, const cases_file_action *found);
__attribute__((warn_unused_result)) core_str_t cases_file_action_result(const cases_actions *actions, const cases_file_action *found);
__attribute__((warn_unused_result)) const cases_file_outcome *cases_file_outcome_of(const cases_actions *actions, uint32_t case_id, uint32_t profile);
__attribute__((warn_unused_result)) core_str_t cases_file_outcome_text(const cases_actions *actions, const cases_file_outcome *found);
__attribute__((warn_unused_result)) uint32_t cases_file_action_room(const cases_actions *actions, uint32_t start, uint32_t bytes);
__attribute__((warn_unused_result)) bool cases_file_ban_holds(const cases_file_outcome *found);

#endif
