#ifndef LIB_SIM_APPRULES_APPRULES_H
#define LIB_SIM_APPRULES_APPRULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/rawfile/rawfile.h"

enum { APPRULES_RULES = 64, APPRULES_NUMBER_MOST = 999, APPRULES_PART_BYTES = 64, APPRULES_ALIGN = 16 };

typedef enum apprules_answer { APPRULES_SAYS_NOT_MINE = 0, APPRULES_SAYS_HOLDS, APPRULES_SAYS_BROKEN } apprules_answer;

typedef enum apprules_state {
    APPRULES_NOT_CHECKED = 0,
    APPRULES_NEVER_LOOKED,
    APPRULES_HOLDS,
    APPRULES_BROKEN
} apprules_state;

typedef apprules_answer (*apprules_check_fn)(void *memory, const rawfile_record *record);
typedef apprules_answer (*apprules_check_end_fn)(const void *memory);

typedef struct apprules_rule {
    const char *part;
    const char *sentence;
    apprules_check_fn check;
    apprules_check_end_fn check_end;
    uint32_t memory_bytes;
    uint32_t number;
} apprules_rule;

typedef struct apprules_config {
    const apprules_rule *table;
    void *memory;
    size_t memory_bytes;
    uint32_t count;
    uint32_t reserved;
} apprules_config;

typedef struct apprules_place {
    uint64_t seq;
    uint32_t system;
    bool at_end;
    uint8_t reserved[3];
} apprules_place;

typedef struct apprules_row {
    const apprules_rule *rule;
    uint64_t looked;
    uint64_t broken;
    apprules_place first;
    apprules_state state;
    uint32_t reserved;
} apprules_row;

typedef struct apprules {
    apprules_row rows[APPRULES_RULES];
    void *memory[APPRULES_RULES];
    apprules_place last;
    uint32_t count;
    uint32_t first;
    bool ready;
    uint8_t reserved[7];
} apprules;

__attribute__((warn_unused_result)) bool apprules_init(apprules *rules, const apprules_config *config);

__attribute__((warn_unused_result)) bool apprules_see(apprules *rules, const rawfile_record *record);
__attribute__((warn_unused_result)) bool apprules_end(apprules *rules);

__attribute__((warn_unused_result)) uint32_t apprules_count(const apprules *rules);
__attribute__((warn_unused_result)) const apprules_row *apprules_row_at(const apprules *rules, uint32_t index);
__attribute__((warn_unused_result)) const apprules_row *apprules_first(const apprules *rules);
__attribute__((warn_unused_result)) uint32_t apprules_broken(const apprules *rules);
__attribute__((warn_unused_result)) const char *apprules_word(apprules_state state);

#endif
