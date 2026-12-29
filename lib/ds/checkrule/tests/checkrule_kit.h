#ifndef LIB_DS_CHECKRULE_TESTS_CHECKRULE_KIT_H
#define LIB_DS_CHECKRULE_TESTS_CHECKRULE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/checkrule/checkrule.h"

enum { CHECKRULE_KIT_BEGAN = 100, CHECKRULE_KIT_TODAY = 130, CHECKRULE_KIT_STATES = 6, CHECKRULE_KIT_STAGES = 6 };

typedef struct checkrule_kit_case {
    checkrule_figures figures;
    checkrule_facts facts;
    checkrule_limits limits;
} checkrule_kit_case;

__attribute__((warn_unused_result)) checkrule_kit_case checkrule_kit_good(void);
void checkrule_kit_runs(checkrule_kit_case *given, uint32_t asked, uint32_t runs);
__attribute__((warn_unused_result)) checkrule_answer checkrule_kit_ask(const checkrule_kit_case *given);
__attribute__((warn_unused_result)) bool checkrule_kit_moves(const checkrule_kit_case *given, checkrule_state state, checkrule_reason reason);
__attribute__((warn_unused_result)) bool checkrule_kit_stays(const checkrule_kit_case *given, checkrule_reason reason);

#endif
