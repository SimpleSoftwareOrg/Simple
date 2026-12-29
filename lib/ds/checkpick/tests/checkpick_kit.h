#ifndef LIB_DS_CHECKPICK_TESTS_CHECKPICK_KIT_H
#define LIB_DS_CHECKPICK_TESTS_CHECKPICK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/checkpick/checkpick.h"

enum { CHECKPICK_KIT_ONE_IN_TEN = 100, CHECKPICK_KIT_EVERY = 1000 };

__attribute__((warn_unused_result)) checkpick_check checkpick_kit_check(uint64_t number, checkrule_state state, uint32_t expected_ms);
__attribute__((warn_unused_result)) const checkpick_answer *checkpick_kit_choose(const checkpick_check *checks, uint32_t count, uint32_t budget_ms,
                                                                                 uint64_t random);
__attribute__((warn_unused_result)) bool checkpick_kit_says(const checkpick_answer *answer, uint32_t place, uint32_t row, checkpick_reason reason);
__attribute__((warn_unused_result)) bool checkpick_kit_draws(const checkpick_check *check, uint64_t random);

#endif
