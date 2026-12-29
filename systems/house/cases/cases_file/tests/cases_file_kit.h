#ifndef SYSTEMS_HOUSE_CASES_CASES_FILE_TESTS_CASES_FILE_KIT_H
#define SYSTEMS_HOUSE_CASES_CASES_FILE_TESTS_CASES_FILE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/house/cases/cases_file/cases_file.h"

enum { FILE_KIT_EDITOR = 9, FILE_KIT_PAYLOAD_BYTES = 40960 };

typedef struct file_kit_person {
    uint32_t profile;
    const char *alias;
    const char *description;
    const char *contacts;
} file_kit_person;

typedef struct file_kit_ban {
    uint32_t case_id;
    uint32_t profile;
    int32_t from;
    int32_t until;
    uint8_t outcome;
    uint8_t scope;
    uint8_t series_count;
    const char *authority;
    const char *reference;
} file_kit_ban;

void file_kit_fold(cases_file_state *state, uint16_t kind, const void *payload, uint32_t bytes);
void file_kit_person_set(cases_file_state *state, const file_kit_person *person);
void file_kit_alias(cases_file_state *state, uint32_t profile, const char *alias);
void file_kit_role(cases_file_state *state, uint32_t case_id, uint32_t profile, uint8_t role);
void file_kit_relate(cases_file_state *state, uint32_t case_id, uint32_t other, uint8_t related);
void file_kit_entry(cases_file_state *state, uint32_t case_id, uint32_t entry, const char *text);
void file_kit_action(cases_file_state *state, uint32_t case_id, uint32_t action, const char *what);
void file_kit_due(cases_file_state *state, uint32_t case_id, uint32_t action, int32_t due);
void file_kit_done(cases_file_state *state, uint32_t case_id, uint32_t action, const char *result);
void file_kit_outcome(cases_file_state *state, const file_kit_ban *ban);
void file_kit_erase_profile(cases_file_state *state, uint32_t profile);
__attribute__((warn_unused_result)) bool file_kit_sound(const cases_file_state *state);
__attribute__((warn_unused_result)) bool file_kit_is(core_str_t text, const char *expected);

#endif
