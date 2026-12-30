#ifndef LIB_DS_LANDSLOW_TESTS_LANDSLOW_KIT_H
#define LIB_DS_LANDSLOW_TESTS_LANDSLOW_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/landslow/landslow.h"

enum { LANDSLOW_KIT_QUESTIONS = 16, LANDSLOW_KIT_LATE_S = 900, LANDSLOW_KIT_STACK_S = 400, LANDSLOW_KIT_ALONE_S = 300 };

typedef struct landslow_kit_world {
    uint32_t count;
    bool step_late[LANDSLOW_STEPS];
    bool alone_late[LANDSLOW_STEPS];
} landslow_kit_world;

typedef struct landslow_kit_result {
    landslow_answer answer;
    char asked[LANDSLOW_KIT_QUESTIONS * 2 + 1];
    uint32_t questions;
} landslow_kit_result;

__attribute__((warn_unused_result)) landslow_kit_world landslow_kit_slow(uint32_t changes, uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) landslow_kit_result landslow_kit_ask(const landslow_kit_world *world);

#endif
