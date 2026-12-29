#ifndef LIB_DS_STEPORDER_TESTS_STEPORDER_PLAIN_H
#define LIB_DS_STEPORDER_TESTS_STEPORDER_PLAIN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/steporder/steporder.h"
#include "lib/ds/steporder/tests/steporder_kit.h"

typedef struct steporder_plain {
    steporder_kit_row rows[STEPORDER_KIT_SHOWN];
    steporder_state states[STEPORDER_KIT_SHOWN];
    uint64_t chains[STEPORDER_KIT_SHOWN];
    bool first[STEPORDER_KIT_SHOWN];
    bool same[STEPORDER_KIT_SHOWN];
    steporder_rule rule;
    uint32_t count;
} steporder_plain;

__attribute__((warn_unused_result)) steporder_begun steporder_plain_begin(steporder_plain *plain, const steporder_kit_row *rows, uint32_t count,
                                                                          const steporder_rule *rule);
__attribute__((warn_unused_result)) steporder_word steporder_plain_next(steporder_plain *plain, uint32_t *step);
void steporder_plain_end(steporder_plain *plain, uint32_t step, steporder_state state, uint8_t digest);
void steporder_plain_stop(steporder_plain *plain);
__attribute__((warn_unused_result)) bool steporder_plain_agrees(const steporder_plain *plain, const steporder *order);

#endif
