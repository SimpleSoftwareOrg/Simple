#ifndef SYSTEMS_HOUSE_CASES_CASES_FILE_SRC_CASES_FILE_GLUE_H
#define SYSTEMS_HOUSE_CASES_CASES_FILE_SRC_CASES_FILE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/house/cases/cases_file/cases_file.h"

typedef struct cases_file_pool {
    char *bytes;
    uint32_t *used;
    uint32_t most;
} cases_file_pool;

void cases_file_people_on_person_set(cases_people *state, const ev_head *head, const cases_person_set *event, ev_bytes tail);
void cases_file_people_on_person_role(cases_people *state, const ev_head *head, const cases_person_role *event);
void cases_file_people_on_related(cases_people *state, const ev_head *head, const cases_related *event);
void cases_file_people_on_erased(cases_people *state, const ev_head *head, const cases_erased *event, ev_bytes tail);
void cases_file_entries_on_entry_added(cases_entries *state, const ev_head *head, const cases_entry_added *event, ev_bytes tail);
void cases_file_actions_on_action_set(cases_actions *state, const ev_head *head, const cases_action_set *event, ev_bytes tail);
void cases_file_actions_on_action_done(cases_actions *state, const ev_head *head, const cases_action_done *event, ev_bytes tail);
void cases_file_actions_on_outcome_set(cases_actions *state, const ev_head *head, const cases_outcome_set *event, ev_bytes tail);

void cases_file_dropped(uint32_t *dropped);
__attribute__((warn_unused_result)) bool cases_file_slice_holds(uint32_t used, uint32_t most, uint32_t start, uint32_t bytes);
__attribute__((warn_unused_result)) bool cases_file_tail_holds(ev_bytes tail, uint32_t bytes);
__attribute__((warn_unused_result)) bool cases_file_day_holds(int32_t day);
void cases_file_cut(const cases_file_pool *pool, uint32_t start, uint32_t bytes);
__attribute__((warn_unused_result)) uint32_t cases_file_put(const cases_file_pool *pool, const unsigned char *bytes, uint32_t count);
__attribute__((warn_unused_result)) uint32_t cases_file_profile_index(const cases_people *people, uint32_t profile);
__attribute__((warn_unused_result)) uint32_t cases_file_link_index(const cases_people *people, uint32_t case_id, uint32_t profile);
__attribute__((warn_unused_result)) uint32_t cases_file_action_index(const cases_actions *actions, uint32_t case_id, uint32_t action);
__attribute__((warn_unused_result)) uint32_t cases_file_outcome_index(const cases_actions *actions, uint32_t case_id, uint32_t profile);
void cases_file_actions_cut(cases_actions *state, uint32_t start, uint32_t bytes);

#endif
