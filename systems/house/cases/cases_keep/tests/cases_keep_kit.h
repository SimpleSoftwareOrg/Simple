#ifndef SYSTEMS_HOUSE_CASES_CASES_KEEP_TESTS_CASES_KEEP_KIT_H
#define SYSTEMS_HOUSE_CASES_CASES_KEEP_TESTS_CASES_KEEP_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_keep/cases_keep.h"

enum { KIT_PAYLOAD_BYTES = 20480, KIT_EDITOR = 9 };

enum { KIT_TAIL_CHECKED = 4096 };

extern const int64_t cases_kit_time_us;

typedef struct cases_kit_case {
    uint32_t case_id;
    uint32_t number;
    uint32_t editor;
    uint32_t assignee;
    int32_t night;
    uint8_t status;
    uint8_t place;
    uint8_t reason;
    const char *title;
    const char *description;
} cases_kit_case;

__attribute__((warn_unused_result)) uint32_t cases_kit_payload(const cases_kit_case *spec, unsigned char *payload, uint32_t cap);
void cases_kit_fold(cases_keep_state *state, uint16_t kind, const void *payload, uint32_t bytes);
void cases_kit_set(cases_keep_state *state, const cases_kit_case *spec);
void cases_kit_open(cases_keep_state *state, uint32_t case_id, const char *title, const char *description);
void cases_kit_grant(cases_keep_state *state, uint32_t case_id, uint32_t person, uint8_t level);
void cases_kit_grant_until(cases_keep_state *state, uint32_t case_id, uint32_t person, int32_t end_day);
void cases_kit_erase(cases_keep_state *state, uint32_t case_id);
void cases_kit_person_gone(cases_keep_state *state, uint32_t person, bool removed);
void cases_kit_started(cases_keep_state *state, uint64_t starts);
void cases_kit_at(int64_t time_us);
__attribute__((warn_unused_result)) bool cases_kit_sound(const cases_keep_state *state);

#endif
