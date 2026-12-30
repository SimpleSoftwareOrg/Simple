#ifndef SYSTEMS_DESK_SHARED_KEY_PLAN_SRC_KEY_PLAN_TABLES_H
#define SYSTEMS_DESK_SHARED_KEY_PLAN_SRC_KEY_PLAN_TABLES_H

#include <stdbool.h>
#include <stdint.h>

typedef struct key_plan_key {
    uint16_t key_code;
    bool shift;
} key_plan_key;

__attribute__((warn_unused_result)) bool key_plan_ascii_key(uint32_t code_point, key_plan_key *key);
__attribute__((warn_unused_result)) bool key_plan_alt_key(uint32_t code_point, key_plan_key *key);

#endif
