#ifndef SYSTEMS_FACTORY_WORK_RUN_STEPS_STEPS_H
#define SYSTEMS_FACTORY_WORK_RUN_STEPS_STEPS_H

#include <stdbool.h>
#include <stdint.h>

enum { STEPS_SHIFT = 56, STEPS_MARK_SHIFT = 62, STEPS_FIELD_MAX = 63 };

enum {
    STEPS_CLONE_FIRST = 1,
    STEPS_CLONE_LAST = 7,
    STEPS_BRIEF_FIRST = 9,
    STEPS_BRIEF_LAST = 14,
    STEPS_HARVEST = 16,
    STEPS_SCAN = 17,
    STEPS_HARVEST_AGAIN = 18,
    STEPS_SCAN_AGAIN = 19,
    STEPS_SAID = 20,
    STEPS_AGENT_CLEAR = 21,
    STEPS_AGENT_CLEAR_AGAIN = 22,
    STEPS_HARVEST_CLEAR = 23,
    STEPS_PUBLISH_FIRST = 24,
    STEPS_PUBLISH_LAST = 39,
    STEPS_PULL = 40,
    STEPS_ISSUES = 41,
    STEPS_DISK = 42,
    STEPS_FOLLOW_FIRST = 43,
    STEPS_FOLLOW_LAST = 44,
    STEPS_GUARD = 45,
    STEPS_DISCARD_FIRST = 48,
    STEPS_DISCARD_LAST = 51
};

__attribute__((warn_unused_result)) uint64_t steps_id(uint64_t run_id, uint8_t field);
__attribute__((warn_unused_result)) bool steps_is(uint64_t step, uint8_t first, uint8_t last);
__attribute__((warn_unused_result)) uint8_t steps_field(uint64_t step);
__attribute__((warn_unused_result)) uint64_t steps_run(uint64_t step);

#endif
