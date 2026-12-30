#ifndef SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_SHEET_STATES_H
#define SYSTEMS_POSTING_SYSTEM_TESTS_POSTING_SHEET_STATES_H

#include <stdbool.h>
#include <stdint.h>
#include "systems/posting/system/tests/posting_kit_type.h"


typedef struct sheet_states_given {
    bool is_taken;
    bool reads_same;
    bool ended;
} sheet_states_given;

void sheet_states_open(ctest_t *test, uint16_t state);
void sheet_states_show(ctest_t *test);
__attribute__((warn_unused_result)) sheet_states_given sheet_states_give(ctest_t *test, bool in_period);
__attribute__((warn_unused_result)) bool sheet_states_tells_of_the_older_message(const char *line);
__attribute__((warn_unused_result)) bool sheet_states_compare_texts(const char *before, const char *after, bool in_period);

#endif
