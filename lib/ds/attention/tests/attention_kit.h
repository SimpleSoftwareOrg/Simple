#ifndef LIB_DS_ATTENTION_TESTS_ATTENTION_KIT_H
#define LIB_DS_ATTENTION_TESTS_ATTENTION_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/attention/attention.h"

enum { ATTENTION_KIT_DAY_S = 86400, ATTENTION_KIT_SECONDS = 60000 };

typedef struct attention_kit_step {
    uint32_t day;
    uint32_t second;
    attention_kind kind;
    uint64_t entry;
} attention_kit_step;

__attribute__((warn_unused_result)) attention_sign attention_kit_sign(attention_kit_step step);
__attribute__((warn_unused_result)) bool attention_kit_run(attention *person, const attention_kit_step *steps, uint32_t count);
__attribute__((warn_unused_result)) bool attention_kit_spend(attention *person, uint32_t day, attention_spent spent);
void attention_kit_paint(const attention_sign *signs, uint32_t count);
__attribute__((warn_unused_result)) bool attention_kit_agrees(const attention *person, const attention_rule *rule, const uint64_t *begins_s);

#endif
