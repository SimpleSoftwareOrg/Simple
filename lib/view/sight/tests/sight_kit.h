#ifndef LIB_VIEW_SIGHT_TESTS_SIGHT_KIT_H
#define LIB_VIEW_SIGHT_TESTS_SIGHT_KIT_H

#include "lib/view/sight/sight.h"

enum { SIGHT_KIT_ME = 21, SIGHT_KIT_OTHER = 99, SIGHT_KIT_FACTS = 7 };

typedef enum {
    SIGHT_KIT_NOTHING = 0,
    SIGHT_KIT_OWN,
    SIGHT_KIT_SHARED,
    SIGHT_KIT_OF_TASK,
    SIGHT_KIT_OF_PROJECT,
    SIGHT_KIT_MAY_USE,
    SIGHT_KIT_WITH_REASON
} sight_kit_fact;

extern const char *const sight_kit_wanted[SIGHT_ROWS][SIGHT_ASKERS];

__attribute__((warn_unused_result)) sight_thing sight_kit_thing(sight_kind kind, uint32_t fact);
__attribute__((warn_unused_result)) sight_thing sight_kit_all(sight_kind kind);
__attribute__((warn_unused_result)) sight_answer sight_kit_answer(char sign);

#endif
