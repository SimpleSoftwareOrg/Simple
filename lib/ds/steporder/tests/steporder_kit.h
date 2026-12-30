#ifndef LIB_DS_STEPORDER_TESTS_STEPORDER_KIT_H
#define LIB_DS_STEPORDER_TESTS_STEPORDER_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/steporder/steporder.h"

enum { STEPORDER_KIT_BEFORES = 3, STEPORDER_KIT_PAIRS = 131072, STEPORDER_KIT_SHOWN = 24 };

typedef struct steporder_kit_row {
    uint32_t expected_ms;
    uint32_t before_count;
    uint32_t befores[STEPORDER_KIT_BEFORES];
    bool changed;
    bool first;
    uint8_t earlier;
} steporder_kit_row;

__attribute__((warn_unused_result)) steporder_begun steporder_kit_begin(steporder *order, const steporder_kit_row *rows, uint32_t count,
                                                                        const steporder_rule *rule);
__attribute__((warn_unused_result)) bool steporder_kit_end(steporder *order, uint32_t step, steporder_state state, uint8_t digest);
__attribute__((warn_unused_result)) const char *steporder_kit_play(steporder *order, const char *ends);
__attribute__((warn_unused_result)) const char *steporder_kit_states(const steporder *order);
__attribute__((warn_unused_result)) bool steporder_kit_counted(const steporder *order, const steporder_counts *counts);

#endif
